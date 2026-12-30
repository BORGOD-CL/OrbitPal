"""USB only. Listen for normalized events from a local Qoder integration."""
from contextlib import closing
import argparse,time
from frame import HooksState
from hooks_server import start_hooks_server
from watch_usb import frame
from weather7 import Weather
from serial_push import SerialPusher
import sqlite3, datetime
from collectors import open_ro,DB_PATH,collect_today_done,SESSION_ACTIVE_TTL_MS
from qoder_hook import slot_id
from task_titles import compact

def active_slots(db):
    rows=db.execute("""
        SELECT DISTINCT a.session_id FROM chat_session_active_turns a
        JOIN chat_sessions s USING(session_id)
        WHERE s.deleted_at IS NULL AND s.archived=0 AND s.session_kind='standard'
        AND a.observed_at>=? LIMIT 72
    """,(int(time.time()*1000)-SESSION_ACTIVE_TTL_MS,))
    return {slot_id(sid) for (sid,) in rows if isinstance(sid,str) and sid}

def failures(db):
    midnight=datetime.datetime.now().replace(hour=0,minute=0,second=0,microsecond=0)
    return db.execute("SELECT COUNT(*) FROM scheduled_task_run_logs "
                      "WHERE status='failed' AND started_at>=?",
                      (int(midnight.timestamp()*1000),)).fetchone()[0]

def sample(hooks):
    stats={}
    slots=set()
    if DB_PATH.exists():
        try:
            with closing(open_ro(DB_PATH)) as db:
                # Different IDE builds may expose only a subset of these tables.
                for key,read in [('active',active_slots),('done',collect_today_done),('failed',failures)]:
                    try:
                        value=read(db)
                    except sqlite3.Error:
                        continue
                    if key=='active':
                        slots=value
                    else:
                        stats[key]=min(255 if key=='failed' else 65535,value)
        except sqlite3.Error:
            pass
    state,active,done=hooks.summary(slots)
    stats['state']=state
    if active or slots:
        stats['active']=active
    if done:
        stats.setdefault('done',done)
    return stats

class DesktopTasks:
    """Use short titles when available, otherwise keep the session number."""
    def __init__(self,hooks,anonymous=False):
        self.anonymous=anonymous
        self.names={}
        self.hooks=hooks
        self.rows={}
        self.serial=0

    def snapshot(self):
        seen={}
        now=time.time()
        if DB_PATH.exists():
            try:
                with closing(open_ro(DB_PATH)) as db:
                    title='NULL'
                    if not self.anonymous and any(r[1]=='title' for r in db.execute('PRAGMA table_info(chat_sessions)')):
                        title='s.title'
                    for sid,ts,label in db.execute(f"""
                        SELECT a.session_id,a.observed_at,{title} FROM chat_session_active_turns a
                        JOIN chat_sessions s USING(session_id)
                        WHERE s.deleted_at IS NULL AND s.archived=0 AND s.session_kind='standard'
                          AND a.observed_at>=? ORDER BY a.observed_at DESC LIMIT 72
                    """,(int(now*1000)-SESSION_ACTIVE_TTL_MS,)):
                        if isinstance(sid,str) and sid and isinstance(ts,(int,float)):
                            self.names[slot_id(sid)]=compact(label)
                            seen[slot_id(sid)]=('R',min(now,ts/1000))
            except sqlite3.Error:
                pass
        stats=sample(self.hooks)
        for key,(state,done) in self.hooks.task_states().items():
            if state=='idle' and not done:
                seen.pop(key,None)
                self.rows.pop(key,None)
                continue
            seen[key]=({'idle':'D','cancelled':'C','error':'F','awaiting':'W','running':'R'}[state],now)
        for key,(code,ts) in seen.items():
            prev=self.rows.get(key)
            if prev is None:
                self.serial+=1
                prev=(self.serial,code,ts,ts)
            number,old,start,end=prev
            if code in 'RW':
                if old not in 'RW':start=ts
                end=now
            elif old in 'RW':end=now
            self.rows[key]=(number,code,start,end)
        self.rows={k:v for k,v in self.rows.items() if k in seen or (v[1] in 'DFC' and now-v[3]<86400)}
        self.names={k:v for k,v in self.names.items() if k in self.rows}
        titles={v[0]:self.names.get(k,'') for k,v in self.rows.items()}
        items=sorted(self.rows.values(),key=lambda r:({'W':0,'R':1}.get(r[1],2),-r[3],r[0]))[:8]
        if items or not stats.get('active'):
            stats.update(task_source='qoder',tasks=[(i,code,min(359999,max(0,int(end-start))),titles[i])
                                                     for i,code,start,end in items])
        return stats

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--port',required=True)
    args=ap.parse_args()
    hooks=HooksState()
    srv=start_hooks_server(hooks)
    wx=Weather()
    p=SerialPusher(args.port)
    seq=0
    try:
        while True:
            seq+=1
            msg=frame('qoder',sample(hooks),seq)
            wx.attach(msg)
            if p.push(msg):
                time.sleep(.16)
                try:p._serial.read(2048)
                except OSError:pass
            time.sleep(3)
    finally:srv.shutdown()
if __name__=='__main__':main()
