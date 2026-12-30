"""Read event headers and optional compact session titles for local USB display."""
from task_titles import index_titles
import hashlib
import argparse,datetime as dt,json,re,time,os
from pathlib import Path
from serial_push import SerialPusher
from watch_usb import frame
from weather7 import Weather,TZ
HEADER=re.compile(rb'^\{"timestamp":"([^"]+)",[^\n]{0,100}?"type":"event_msg","payload":\{"type":"(task_started|task_complete|turn_aborted|task_failed)"')
class Counter:
    def __init__(self,root,anonymous=False):
        self.root=Path(root)
        self.offsets={}
        self.anonymous=anonymous
        self.latest={}
        self.ids={}
        self.completed={}
        self.waiting=None
        self.running={}
        self.done={}
        self.fail_until={}
    def scan(self):
        now=dt.datetime.now(TZ)
        day=now.date()
        for d in (day,day-dt.timedelta(days=1)):
            for path in sorted((self.root/d.strftime('%Y/%m/%d')).glob('rollout-*.jsonl')):
                self.read(path,day)
        for path in list(self.running):
            if path not in self.offsets:continue
            self.read(path,day)
        self.live=set()
        for path in self.running:
            try:
                if time.time()-path.stat().st_mtime<900:self.live.add(path)
            except OSError:pass
        active=len(self.live)
        self.fail_until={p:t for p,t in self.fail_until.items() if t>time.time()}
        return dict(state="error" if self.fail_until else "running" if active else "idle",active=min(active,8),done=min(self.done.get(day,0),65535))
    def snapshot(self):
        stats=self.scan()
        rows=[]
        now=time.time()
        waiting=self.waiting() if self.waiting else set()
        for path,(kind,at,elapsed) in self.latest.items():
            if kind=='R' and path not in self.live:continue
            if kind!='R' and now-at>86400:continue
            sid=path.stem[-36:]
            if kind=='R' and hashlib.sha256(sid.encode()).hexdigest()[:16] in waiting:
                kind='W'
            seconds=max(0,int(now-at)) if kind in ('R','W') else elapsed
            rows.append((kind,at,path,seconds,sid))
        rows.sort(key=lambda r:({'W':0,'R':1}.get(r[0],2),-r[1],str(r[2])))
        titles={} if self.anonymous else index_titles(self.root.parent/'session_index.jsonl',{r[4] for r in rows[:8]})
        stats['tasks']=[(self.ids[path],kind,min(seconds,359999),titles.get(sid,''))
                        for kind,_,path,seconds,sid in rows[:8]]
        return stats

    def read(self,path,day):
        try:
            size=path.stat().st_size
            pos=self.offsets.get(path,0)
            if size==pos:return
            if size<pos:
                for date,n in self.completed.pop(path,{}).items():self.done[date]-=n
                self.latest.pop(path,None)
                self.running.pop(path,None)
                self.fail_until.pop(path,None)
            with path.open("rb") as src:
                src.seek(0 if size<pos else pos)
                while src.tell()<size:
                    header=src.readline(256)
                    if not header:break
                    tail=header
                    while not tail.endswith(b'\n'):
                        tail=src.readline(65536)
                        if not tail:return
                    match=HEADER.match(header)
                    if match:
                        stamp,kind=match.groups()
                        try:
                            instant=dt.datetime.fromisoformat(stamp.decode().replace('Z','+00:00'))
                            at=instant.timestamp()
                        except (ValueError,OverflowError,OSError):
                            self.offsets[path]=src.tell()
                            continue
                        self.ids.setdefault(path,len(self.ids)+1)
                        code={b'task_started':'R',b'task_complete':'D',b'turn_aborted':'C',b'task_failed':'F'}[kind]
                        self.latest[path]=(code,at,max(0,int(at-self.running.get(path,at))))
                        self.fail_until.pop(path,None)
                        if kind==b'task_failed':
                            self.fail_until[path]=at+12
                        if kind==b'task_started': self.running[path]=at
                        else:
                            self.running.pop(path,None)
                            if kind==b'task_complete':
                                when=instant.astimezone(TZ).date()
                                totals=self.completed.setdefault(path,{})
                                totals[when]=totals.get(when,0)+1
                                self.done[when]=self.done.get(when,0)+1
                    self.offsets[path]=src.tell()
        except (OSError,ValueError):return

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--port')
    ap.add_argument('--once',action='store_true')
    args=ap.parse_args()
    counter=Counter(Path.home()/'.codex/sessions')
    if args.once:print(counter.scan());return
    if not args.port:ap.error('Specify the exact application CDC port')
    from serial.tools import list_ports
    def valid():
        return any(p.device==args.port and p.vid==0x303A and "JTAG" not in (p.description or "") for p in list_ports.comports())
    wx=Weather()
    conn=SerialPusher(args.port)
    seq=0
    while True:
        seq=(seq+1)%1000000
        snap=counter.scan()
        if valid():
            msg=frame('codex',snap,seq)
            wx.attach(msg)
            if conn.push(msg):
                time.sleep(.16)
                try:
                    ack=conn._serial.read(2048)
                    if b'BSI codex' in ack:
                        if seq==1 or seq%60==0:print("codex",seq,snap,"weather",bool(wx.payload),flush=True)
                    elif seq%6==0:conn._last_week=None
                except OSError: pass
        time.sleep(4.8)

if __name__=='__main__':main()
