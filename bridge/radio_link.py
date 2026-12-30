"""Opt-in BLE adapter. Keep titles, settings and gift data off the wireless link."""
import json,os,re,select,subprocess,time
from serial.tools.list_ports import comports
from serial_push import is_bridge_port

def compact(data):
    packet=json.loads(data)
    for field in ('tasks','pref','gift','wx7','test_view'):
        packet.pop(field,None)
    return json.dumps(packet,separators=(',',':')).encode()+b'\n'

class Radio:
    wireless=True
    in_waiting=8192
    def __init__(self,exe,name):
        if not re.fullmatch('[0-9a-f]{8}',name):raise ValueError('Invalid device')
        self.proc=subprocess.Popen([str(exe),'--radio',name],stdin=subprocess.PIPE,stdout=subprocess.PIPE,bufsize=0)
        self.next=0
    def wait(self):
        until=time.monotonic()+55
        while time.monotonic()<until:
            self.usb()
            if select.select([self.proc.stdout],[],[],.2)[0]:
                if self.proc.stdout.readline()==b'RADIO_READY\n':return
                raise OSError('BLE connection unavailable')
        raise OSError('BLE timeout')
    def usb(self):
        if time.monotonic()>=self.next:
            self.next=time.monotonic()+.8
            if any(is_bridge_port(p) for p in comports()):raise OSError('USB takes priority')
    def read(self,size):
        self.usb()
        if not select.select([self.proc.stdout],[],[],.05)[0]:return b''
        result=self.proc.stdout.read(size)
        if not result:raise OSError('BLE disconnected')
        return result
    def write(self,data):
        frame=compact(data)
        if self.proc.stdin.write(frame)!=len(frame):raise OSError('BLE write failed')
        return len(data)
    def close(self):
        self.proc.stdin.close()
        try:self.proc.wait(1)
        except subprocess.TimeoutExpired:self.proc.kill();self.proc.wait()
        self.proc.stdout.close()
