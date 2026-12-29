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
