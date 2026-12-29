"""Read only local turn event headers. Do not forward messages, paths, IDs or names."""
import argparse,datetime as dt,json,re,time,os
from pathlib import Path
from serial_push import SerialPusher
from watch_usb import frame
from weather7 import Weather,TZ
HEADER=re.compile(rb'^\{"timestamp":"([^"]+)",[^\n]{0,100}?"type":"event_msg","payload":\{"type":"(task_started|task_complete|turn_aborted|task_failed)"')
class Counter:
    def __init__(self,root):
        self.root=Path(root)
        self.offsets={}
        self.running={}
        self.done={}
        self.fail_until={}
    def scan(self):
        now=dt.datetime.now(TZ)
        day=now.date()
        for d in (day,day-dt.timedelta(days=1)):
            for path in (self.root/d.strftime('%Y/%m/%d')).glob('rollout-*.jsonl'):
                self.read(path,day)
        for path in list(self.running):
            if path not in self.offsets:continue
            self.read(path,day)
        active=sum(1 for path in self.running if path.exists() and time.time()-path.stat().st_mtime<900)
        self.fail_until={p:t for p,t in self.fail_until.items() if t>time.time()}
        return dict(state="error" if self.fail_until else "running" if active else "idle",active=min(active,8),done=min(self.done.get(day,0),65535))
    def read(self,path,day):
        try:
            size=path.stat().st_size
            pos=self.offsets.get(path,0)
            if size==pos:return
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
                        self.fail_until.pop(path,None)
                        if kind==b'task_failed':
                            self.fail_until[path]=dt.datetime.fromisoformat(stamp.decode().replace('Z','+00:00')).timestamp()+12
                        if kind==b'task_started': self.running[path]=True
                        else:
                            self.running.pop(path,None)
                            if kind==b'task_complete':
                                when=dt.datetime.fromisoformat(stamp.decode().replace("Z","+00:00")).astimezone(TZ).date()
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
