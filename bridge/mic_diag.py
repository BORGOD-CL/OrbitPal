"""Local stereo capture. No speech recognition, clipboard, or automatic playback."""
import argparse,base64,datetime,os,time,wave,tempfile
from pathlib import Path
import serial
from serial.tools.list_ports import comports
from codex_local import Counter
from watch_usb import frame
from weather7 import Weather
from serial_push import encode_usb

class Capture:
    def __init__(self):
        self.size=0
        self.raw=bytearray()
    def feed(self,line):
        if line.startswith(b'WAV '):
            self.size=int(line.split()[1])*4
            if not 16000<=self.size<=1280000:raise ValueError('length')
        elif line.startswith(b'@'):
            self.raw.extend(base64.b64decode(line[1:],validate=True))
            if len(self.raw)>self.size:raise ValueError('overflow')
        elif line==b'WAV_END':
            if not self.size or self.size!=len(self.raw):raise ValueError('truncated')
            return self.raw

def save(folder,raw):
    stamp=datetime.datetime.now().strftime('Mic-%Y%m%d-%H%M%S-%f')
    path=folder/(stamp+'.wav')
    with tempfile.NamedTemporaryFile(dir=folder,delete=False) as tmp:
        with wave.open(tmp,'wb') as w:
            w.setparams((2,2,16000,0,'NONE','NONE'))
            w.writeframes(raw)
    os.replace(tmp.name,path)
    return path

def listen(port,folder,stats,weather,test):
    capture=Capture() if test else None
    status='loopcheck' if test else 'wavready'
    deadline=time.monotonic()+15
    buf=b'';seq=0;next_send=0;week=None
    while True:
        now=time.monotonic()
        if capture and now>deadline:
            if test:raise TimeoutError()
            capture=None;status='packet';next_send=0
        if now>=next_send:
            seq+=1
            msg=frame('codex',stats(),seq);msg['ptt']=status
            if weather and weather.payload and weather.payload!=week:weather.attach(msg)
            port.write(encode_usb(msg))
            next_send=now+3;status='wavready'
        buf+=port.read(max(1,min(port.in_waiting,8192)))
        if len(buf)>65536:raise OSError('line overflow')
        while b'\n' in buf:
            line,buf=buf.split(b'\n',1);line=line.strip()
            if line.startswith(b'BSI codex '):
                if seq<4:print('Connected',line[:48],flush=True)
                if 'wx7' in msg and (' wx='+msg['wx7'].split(',')[1]+' ').encode() in line:week=msg['wx7']
            if line==b'WAV_BEGIN':
                capture=Capture();deadline=now+35;print('Recording',flush=True)
            elif line==b'WAV_CANCEL':
                capture=None;print('Cancelled',flush=True)
            elif line.startswith(b'MIC_TIMING '):print(line[:70],flush=True)
            elif capture and line.startswith((b'WAV ',b'@',b'WAV_END')):
                try:
                    raw=capture.feed(line)
                    if raw is None:continue
                    if test:
                        import numpy as np
                        assert raw==np.arange(640000,dtype='<i2').tobytes()
                        with tempfile.TemporaryDirectory() as d:
                            with wave.open(str(save(Path(d),raw)),'rb') as w:
                                assert w.getparams()[:4]==(2,2,16000,320000)
                                assert w.readframes(320000)==raw
                        print('PASS stereo 20s 1280000 bytes and WAV readback');return
                    path=save(folder,raw)
                    print('Saved',path.name,len(raw)/64000,'seconds',flush=True)
                    status='saved';del raw
                except (ValueError,OSError,wave.Error) as e:
                    if test:raise
                    print(type(e).__name__,flush=True);status='packet'
                capture=None;next_send=0

if __name__=='__main__':
    args=argparse.ArgumentParser()
    args.add_argument('--serial',required=True)
    args.add_argument('--test',action='store_true')
    args.add_argument('--out',type=Path,required=True)
    a=args.parse_args()
    a.out.mkdir(mode=0o700,parents=True,exist_ok=True)
    stats=Counter(Path.home()/'.codex/sessions').scan
    weather=None if a.test else Weather()
    while True:
        devices=[p for p in comports() if p.vid==0x303a and 'ESP32-S3-DevKitC' in (p.description or '') and p.serial_number==a.serial]
        if len(devices)==1:
            try:
                with serial.Serial(devices[0].device,115200,timeout=.05,write_timeout=1,exclusive=True) as port:
                    listen(port,a.out,stats,weather,a.test)
                    if a.test:break
            except (OSError,serial.SerialException) as e:
                if a.test:raise
                print(type(e).__name__,flush=True)
        if a.test:raise RuntimeError('board unavailable')
        time.sleep(2)
