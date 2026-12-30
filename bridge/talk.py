"""Local USB watch bridge. Raw audio exists only in memory and is not logged."""
from draft_text import clean_draft
import argparse,base64,datetime,json,os,subprocess,sys,time
from pathlib import Path
from serial.tools.list_ports import comports
from serial_push import is_bridge_port
import serial
from watch_usb import frame
from serial_push import encode_usb
from weather7 import Weather
from preferences import Controls,location
BUNDLED=bool(getattr(sys,'frozen',False))
HERE=Path(sys.executable if BUNDLED else __file__).resolve().parent
CONFIG=Path.home()/'Library/Application Support/OrbitPal' if BUNDLED else HERE
def incomplete(text,seconds):
    units=sum(c.isalnum() for c in text)
    return units==0 or (seconds>=1.45 and units<=2) or (seconds>=3 and units<seconds*1.15)

class Speech:
    def __init__(self):
        self.model=None
        self.reason='empty'
        self.native=HERE/'LocalSpeech'
    def transcribe(self,pcm):
        import numpy as np
        self.reason='quiet'
        v=np.frombuffer(pcm,dtype='<i2').astype('float32')/32768
        if v.size<4000:return ''
        v-=v.mean()
        if np.sqrt(np.mean(v*v))<.00035:return ''
        seconds=v.size/16000
        # Button clicks can dominate the peak. Normalize by speech-level percentiles.
        scale=max(.003,float(np.percentile(np.abs(v),99.7)))
        v=np.clip(v*min(65,.70/scale),-.99,.99)
        v=np.pad(v,(3200,8000))
        print("Audio seconds",round(seconds,2),flush=True)
        first=""
        r=None
        self.reason='empty'
        if self.native.is_file():
            try:
                r=subprocess.run([str(self.native)],input=(v*32767).astype('<i2').tobytes(),
                                 stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,timeout=9)
                text=' '.join(r.stdout.decode().split())
                if r.returncode==0 and text:
                    print('ASR macOS chars',len(text),flush=True)
                    if not incomplete(text,seconds):return text
                    first=text
                    self.reason='short'
            except (OSError,subprocess.TimeoutExpired,UnicodeError):pass
        if BUNDLED:
            # This app deliberately excludes Whisper. Preserve the actual failure.
            if not first and (r is None or r.returncode):
                self.reason='engine'
            return ''
        if self.model is None:
            if not BUNDLED and os.getenv('WATCH_INSTALL_FALLBACK')=='1':
                import importlib.util,shutil
                if not all(importlib.util.find_spec(k) for k in ('faster_whisper','opencc')):
                    cmd=['uv','pip','install','--python',sys.executable] if shutil.which('uv') else [sys.executable,'-m','pip','install']
                    subprocess.run(cmd+['-r',str(HERE/'requirements-voice.txt')],check=True,timeout=300)
            from faster_whisper import WhisperModel
            from opencc import OpenCC
            self.cc=OpenCC("t2s")
            self.model=WhisperModel('base',device="cpu",compute_type="int8",local_files_only=os.getenv("WATCH_INSTALL_FALLBACK")!="1",cpu_threads=4)
        print('ASR Whisper',flush=True)
        parts,_=self.model.transcribe(v,beam_size=5,vad_filter=not first,condition_on_previous_text=False,
              language='zh' if any('一'<=c<='鿿' for c in first) else None,
              vad_parameters={'min_silence_duration_ms':600,'min_speech_duration_ms':120})
        candidate=self.cc.convert(' '.join(''.join(p.text for p in parts if p.no_speech_prob<.72).split()))
        print('ASR Whisper chars',len(candidate),flush=True)
        if incomplete(candidate,seconds):
            if first or candidate:self.reason='short'
            return ''
        return candidate
class Audio:
    def __init__(self):
        self.size=0;self.data=bytearray()
    def feed(self,line):
        if line.startswith(b'PTT '):
            self.size=int(line.split()[1])*2
            self.data.clear()
            if not 8000<=self.size<=640000:raise ValueError('audio length')
        elif line.startswith(b'@'):
            chunk=base64.b64decode(line[1:],validate=True)
            if not self.size or len(self.data)+len(chunk)>self.size:raise ValueError('packet overrun')
            self.data.extend(chunk)
        elif line==b'PTT_END':
            if not self.size or len(self.data)!=self.size:raise ValueError('truncated audio')
            return self.data
def monitor(read_stats):
    """Report aggregate changes only, never session labels or identifiers."""
    previous=None
    def read():
        nonlocal previous
        stats=read_stats()
        key=(stats['state'],stats.get('active',0),stats.get('done'),stats.get('failed'))
        if key!=previous:
            print('Agent state=%s active=%d done=%s failed=%s'%key,flush=True)
            previous=key
        return stats
    return read

def with_review(read,hooks):
    def sample():
        data=read()
        # When task rows are available, ignore stale or unrelated hook events.
        if 'tasks' in data:
            waiting=any(row[1]=='W' for row in data['tasks'])
        else:
            waiting=bool(hooks.waiting_slots())
        if waiting:
            return dict(data,state='awaiting')
        return data
    return sample

class CompletionTone:
    def __init__(self):
        self.previous=None
        self.last={}

    def update(self,stats,now,blocked):
        previous=self.previous
        state=stats['state']
        self.previous=(state,stats.get('done'),now)
        if blocked or previous is None or now-previous[2]>8:
            return None
        cue=None
        if state!=previous[0] and state in ('awaiting','error'):
            cue='review' if state=='awaiting' else 'failed'
        elif state=='idle' and previous[0] in ('running','awaiting') and previous[1] is not None and stats.get('done',0)>previous[1]:
            cue='ding'
        if cue is None or now-self.last.get(cue,-100)<10:
            return None
        self.last[cue]=now
        return cue

class NativeDisconnect(OSError):
    """A USB failure interrupted a native dictation attempt."""

def listen(port,platform,speech,read_stats,wx,chime=False,native=False,review_slots=None):
    import select
    tone=CompletionTone()
    seen_slots=set()
    capable=False
    in_native=False
    received_status=False
    controls=Controls()
    wireless=getattr(port,'wireless',False)
    radio_request=None
    probe=None
    update=None
    confirmed=None
    acknowledged=time.monotonic()
    seq=0;next_push=0;week=None;target=None;pending='ready';buf=b'';record=None;timeout=0
    def close_target():
        nonlocal target,record,in_native
        if in_native and target:
            try:
                status,_=target.communicate('cancel\n',timeout=2)
                print('Native recovery', 'cancelled' if status.strip()=='closed' else 'manual',flush=True)
            except (OSError,subprocess.TimeoutExpired):
                print('Native recovery manual',flush=True)
        in_native=False
        if target:
            try:target.stdin.close()
            except (BrokenPipeError,ValueError):pass
            try:target.wait(1)
            except subprocess.TimeoutExpired:target.kill();target.wait()
        target=None;record=None
    try:
        while True:
            now=time.monotonic()
            if not record and now-acknowledged>16 and pending=='ready':
                print('Device timeout',flush=True)
                raise OSError('No matching firmware reply')
            if record and now>timeout:close_target();pending='packet';next_push=0
            if review_slots and not record:
                slots=review_slots()
                if slots!=seen_slots:
                    seen_slots=slots
                    next_push=0
            if BUNDLED and not record and pending=='ready' and now-acknowledged<6:
                if probe is not None and probe.poll() is not None:
                    result=probe.communicate()[0].strip()
                    print("Permission",result if result in ("allowed","denied") else "unknown",flush=True)
                    probe=None
                update=controls.poll()
                if update=="permission":
                    update=None
                    if probe is None:
                        try:
                            probe=subprocess.Popen([str(HERE/"VoiceDraft"),"--permission"],
                                stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,text=True)
                        except OSError:
                            print("Permission unknown",flush=True)
                if update=='sync':
                    print("Forecast request" if wx.refresh() else "Forecast disabled",flush=True)
                    update=None
                    week=None
                if update:next_push=0
            if now>=next_push:
                seq+=1
                stats=read_stats()
                if chime:
                    cue=tone.update(stats,now,record is not None or pending!='ready')
                    if cue:
                        pending=cue
                msg=frame(platform,stats,seq);msg['ptt']=pending
                if update:
                    if update.startswith("pair="):
                        radio_request=(seq,update[5:])
                    msg['pref']=update
                    update=None
                elif wx.payload and week!=wx.payload:wx.attach(msg)
                b=encode_usb(msg)
                if port.write(b)!=len(b):raise OSError("short write")
                next_push=now+3;pending='ready'
            raw=port.read(max(1,min(port.in_waiting,8192)))
            if not raw:continue
            buf+=raw
            if len(buf)>65536:raise OSError('line overflow')
            while b'\n' in buf:
                line,buf=buf.split(b'\n',1);line=line.strip()
                if line.startswith(b'BSI '):
                    if not line.startswith(b'BSI '+platform.encode()+b' '):
                        print('Profile mismatch',flush=True)
                        raise OSError('firmware mismatch')
                    acknowledged=time.monotonic()
                    confirmed=str(seq).encode() if (' id=%d '%seq).encode() in line else None
                    city=line.partition(b' city=')[2].partition(b' ')[0]
                    if city in (b'0',b'1',b'2') and hasattr(wx,'select') and wx.select(int(city)):
                        week=None
                        next_push=0
                    elif 'wx7' in msg and (' wx='+msg['wx7'].split(',')[1]+' ').encode() in line and confirmed:
                        week=msg['wx7']
                        if BUNDLED:print('Forecast saved',flush=True)
                    if wireless:
                        print('Radio connected',flush=True)
                        continue
                    if BUNDLED:
                        parts=dict(part.split(b"=",1) for part in line.split() if b"=" in part)
                        bat=parts.get(b"bat",b"-1")
                        fw=parts.get(b"fw",b"unknown")
                        if bat.lstrip(b"-").isdigit() and len(bat)<=4 and len(fw)<=16:
                            print("Device info",bat.decode("ascii","ignore"),fw.decode("ascii","ignore"),flush=True)
                    if not received_status and b' before=' in line:
                        received_status=True
                        import re
                        stats={k:int(v) for k,v in re.findall(r'(\w+)=(-?\d+)',line.decode('ascii',errors='ignore'))}
                        before=stats.get('before',0)
                        print("On reconnect", {k:stats.get(k) for k in ('up','reset','bat','mv','chg','naps','secs','errs','rec','busy','s','page','asleep')},
                              "clock offset seconds",before-stats.get('epoch',before) if before>=1704067200 else 'unknown',flush=True)
                    if seq<=3 or seq%120==0:print("watch connected",platform,"weather saved",bool(week),flush=True)
                if line.startswith(b'PREFS ') and confirmed:
                    fields=line.split()
                    if len(fields)==18 and fields[1]==confirmed and all(x.lstrip(b'-').isdigit() for x in fields[2:-1]):
                        confirmed=None
                        if radio_request and radio_request[0]==seq:
                            if fields[2]==b'1':
                                CONFIG.mkdir(mode=0o700,parents=True,exist_ok=True)
                                binding=CONFIG/(platform+'.radio')
                                if radio_request[1]=='off':binding.unlink(missing_ok=True)
                                else:binding.write_text(radio_request[1])
                            radio_request=None
                        if fields[-2]==b'3':
                            cfg=location(fields[-1].decode('ascii','replace'))
                            if not cfg:continue
                            if wx.select(3,cfg):
                                week=None
                                next_push=0
                        elif fields[-1]!=b'-':continue
                        controls.active=True
                        if BUNDLED:print('Prefs',controls.session,*line.decode('ascii').split()[2:],flush=True)
                if line.startswith(b'MIC_TIMING ') and record:
                    print(line[:64].decode('ascii',errors='ignore'),flush=True)
                if line==b'NATIVE_CAP':
                    capable=True
                if line==b'PTT_BEGIN':
                    close_target();record=Audio();timeout=now+(55 if wireless else 32)
                    attempt=native and capable and platform=='codex'
                    capable=False
                    args=[str(HERE/'VoiceDraft')]+(['--native'] if attempt else [])+[platform]
                    target=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
                    if not attempt:print("Voice route local",flush=True)
                    if attempt:
                        if not select.select([target.stdout],[],[],1.5)[0]:
                            close_target();pending='manual';next_push=0
                        elif target.stdout.readline().strip()=='native':
                            in_native=True
                            print('Voice route native',flush=True)
                            pending='native';next_push=0
                        else:
                            print('Voice route local',flush=True)
                elif in_native and line in (b'NATIVE_END',b'NATIVE_CANCEL',b'PTT_CANCEL',b'PTT_END'):
                    finish=line==b'NATIVE_END'
                    try:
                        status,_=target.communicate('finish\n' if finish else 'cancel\n',timeout=2)
                        pending='ready' if status.strip()=='closed' else 'manual'
                        print('Native control', 'finish' if finish else 'cancel', pending,flush=True)
                    except (OSError,subprocess.TimeoutExpired):
                        pending='manual'
                    in_native=False
                    close_target();next_push=0
                elif in_native and line in (b'NATIVE_ACK',b'NATIVE_LIVE'):
                    print('Native device',line.decode('ascii'),flush=True)
                elif in_native:
                    continue
                elif line==b'PTT_CANCEL':
                    close_target()
                    print('Voice cancelled',flush=True)
                elif record and line.startswith((b'PTT ',b'@',b'PTT_END')):
                    try:
                        pending="packet"
                        pcm=record.feed(line)
                        if pcm is None:pending="ready";continue
                        pending="engine"
                        print('Voice transcribing',flush=True)
                        text=clean_draft(speech.transcribe(pcm))
                        if text:
                            reply,_=target.communicate(text+'\n',timeout=5)
                            target=None
                            result=reply.strip()
                            if result in ('denied','noeditor','moved','nomenu','selection','changed','unconfirmed'):
                                print('Paste fallback',result,flush=True)
                                result='copied'
                            pending=result if result in ('inserted','copied') else 'empty'
                        else:pending=speech.reason
                        del pcm,text
                    except Exception as exc:
                        print("Voice failure",pending,type(exc).__name__,flush=True)
                    print("Voice status",pending,flush=True)
                    close_target();next_push=0
    except (OSError,serial.SerialException) as exc:
        if in_native:
            raise NativeDisconnect() from exc
        raise
    finally:close_target()
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('platform',choices=['qoder','codex'])
    ap.add_argument('--serial',help='USB serial number to follow across reconnects')
    ap.add_argument('--clipboard-only',action='store_true',
                    help='Copy local dictation without inserting it into an editor')
    ap.add_argument('--status',action='store_true',help='Log only aggregate task state transitions')
    ap.add_argument('--chime',action=argparse.BooleanOptionalAction,default=None,
                    help='Request task cues. On by default for both profiles. Device preferences take precedence.')
    ap.add_argument('--codex-hooks',action='store_true',help='Receive optional local permission events')
    ap.add_argument('--native-dictation',action='store_true',help=argparse.SUPPRESS)
    ap.add_argument('--anonymous',action='store_true',help='Use session numbers without reading titles')
    args=ap.parse_args()
    if args.chime is None:args.chime=True
    if args.native_dictation:
        ap.error('USB microphone is unavailable in this build. Omit --native-dictation for local transcription.')
    if args.clipboard_only:
        os.environ['ORBITPAL_CLIPBOARD_ONLY']='1'
    if not (HERE/'VoiceDraft').is_file():sys.exit('Compile VoiceDraft.swift first')
    if args.platform=='codex':
        from codex_local import Counter
        counter=Counter(Path.home()/'.codex/sessions',anonymous=args.anonymous)
        stats=counter.snapshot
        if args.codex_hooks:
            from frame import HooksState
            from hooks_server import start_hooks_server
            hooks=HooksState()
            server=start_hooks_server(hooks,18789)
            counter.waiting=hooks.waiting_slots
            stats=with_review(stats,hooks)
    else:
        from qoder_local import HooksState,start_hooks_server,DesktopTasks
        hooks=HooksState();server=start_hooks_server(hooks)
        stats=DesktopTasks(hooks,anonymous=args.anonymous).snapshot
    if args.status:stats=monitor(stats)
    speech=Speech();wx=Weather()
    print('Local ASR ready',flush=True)
    while True:
        devices=[p for p in comports() if is_bridge_port(p) and (not args.serial or p.serial_number==args.serial)]
        if len(devices)==1:
            try:
                with serial.Serial(devices[0].device,115200,timeout=.05,write_timeout=1,exclusive=True) as port:
                    listen(port,args.platform,speech,stats,wx,args.chime,args.native_dictation,
                           counter.waiting if args.platform=="codex" else hooks.waiting_slots)
            except NativeDisconnect:
                args.native_dictation=False
                print('Native USB disconnected; using local ASR until bridge restart',flush=True)
            except (OSError,serial.SerialException) as ex:print('Bridge unavailable',type(ex).__name__,flush=True)
        else:
            print('Device missing' if not devices else 'Multiple devices',flush=True)
            binding=CONFIG/(args.platform+'.radio')
            if BUNDLED and not devices and binding.is_file() and not args.serial:
                from radio_link import Radio
                link=None
                try:
                    link=Radio(HERE.parents[1]/'MacOS/OrbitPal',binding.read_text().strip())
                    link.wait()
                    listen(link,args.platform,speech,stats,wx,args.chime,False,
                           counter.waiting if args.platform=="codex" else hooks.waiting_slots)
                except (OSError,ValueError) as ex:
                    print('Radio disconnected',type(ex).__name__,flush=True)
                finally:
                    if link:link.close()
        time.sleep(2)
if __name__=="__main__":
    if sys.argv[1:]==['--doctor']:
        import numpy
        from codex_local import Counter
        from qoder_local import DesktopTasks,HooksState
        for name in ('LocalSpeech','VoiceDraft'):
            if not os.access(HERE/name,os.X_OK):sys.exit('Missing '+name)
        for profile in ('codex','qoder'):
            data=encode_usb(frame(profile,dict(state='idle'),1))
            assert json.loads(data)[profile]['state']=='idle'
        print('OrbitPal bridge OK')
    else:main()
