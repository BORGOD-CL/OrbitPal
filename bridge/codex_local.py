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
        self.questions={}
        self.running={}
        self.done={}
        self.next_discovery=0.0
        self.fail_until={}
    def scan(self):
        now=dt.datetime.now(TZ)
        day=now.date()
        for d in (day,day-dt.timedelta(days=1)):
            for path in sorted((self.root/d.strftime('%Y/%m/%d')).glob('rollout-*.jsonl')):
                self.read(path,day)
        # Resuming a thread appends to the file in its original date folder.
        # Discover by metadata periodically, then follow already seen files.
        current={self.root/d.strftime('%Y/%m/%d') for d in (day,day-dt.timedelta(days=1))}
        if time.monotonic()>=self.next_discovery:
            self.next_discovery=time.monotonic()+15
            cutoff=time.time()-86400
            for path in self.root.glob('[0-9][0-9][0-9][0-9]/[0-9][0-9]/[0-9][0-9]/rollout-*.jsonl'):
                if path.parent in current or path in self.offsets:continue
                try:
                    if not path.is_symlink() and path.stat().st_mtime>=cutoff:self.read(path,day)
                except OSError:continue
        for path in list(self.offsets):
            if path.parent not in current:self.read(path,day)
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
            if kind=='R' and (any(self.questions.get(path,{}).values()) or hashlib.sha256(sid.encode()).hexdigest()[:16] in waiting):
                kind='W'
                stats['state']='awaiting'
            seconds=max(0,int(now-at)) if kind in ('R','W') else elapsed
            rows.append((kind,at,path,seconds,sid))
        rows.sort(key=lambda r:({'W':0,'R':1}.get(r[0],2),-r[1],str(r[2])))
        titles={} if self.anonymous else index_titles(self.root.parent/'session_index.jsonl',{r[4] for r in rows[:8]})
        stats['tasks']=[(self.ids[path],kind,min(seconds,359999),titles.get(sid,''))
                        for kind,_,path,seconds,sid in rows[:8]]
        return stats

    def review_event(self,path,line):
        # Decode only bounded tool envelopes. Never persist prompts or answers.
        if path not in self.running or b'"response_item"' not in line[:180]:
            return
        if not any(marker in line for marker in (b'request_user_input',b'"function_call_output"',b'<send_user_message_question_reply>')):
            return
        try:
            p=json.loads(line)['payload']
            kind=p['type']
            key=p.get('call_id')
            pending=self.questions.setdefault(path,{})
            if kind=='message' and p.get('role')=='user':
                text=p['content'][0]['text'].strip()
                tag='send_user_message_question_reply'
                if not (text.startswith('<'+tag+'>') and text.endswith('</'+tag+'>')):
                    return
                for item in json.loads(text.split('>',1)[1].rsplit('<',1)[0]):
                    name,answered,index=json.loads(item['questionItemId'])
                    if name=='request_user_input_async' and answered in pending:
                        pending[answered]=False
            elif isinstance(key,str) and 0<len(key)<=160:
                if kind=='function_call' and p.get('name') in ('request_user_input_async','request_user_input'):
                    pending.setdefault(key,p['name'])
                elif kind=='function_call_output' and pending.get(key):
                    if pending[key]=='request_user_input_async':
                        try:
                            if json.loads(p['output']).get('accepted') is True:return
                        except (ValueError,AttributeError,TypeError):pass
                    pending[key]=False
        except (ValueError,KeyError,IndexError,TypeError,AttributeError,RecursionError):
            return

    def read(self,path,day):
        try:
            size=path.stat().st_size
            pos=self.offsets.get(path,0)
            if size==pos:return
            if size<pos:
                for date,n in self.completed.pop(path,{}).items():self.done[date]-=n
                self.questions.pop(path,None)
                self.latest.pop(path,None)
                self.running.pop(path,None)
                self.fail_until.pop(path,None)
            with path.open("rb") as src:
                src.seek(0 if size<pos else pos)
                while src.tell()<size:
                    header=src.readline(256)
                    if not header:break
                    prefix=tail=header
                    while not tail.endswith(b'\n'):
                        tail=src.readline(65536)
                        if not tail:return
                        if len(prefix)<65536:prefix+=tail
                    match=HEADER.match(header)
                    if not match and len(prefix)<=65536 and prefix.endswith(b'\n'):
                        self.review_event(path,prefix)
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
                        self.questions.pop(path,None)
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
