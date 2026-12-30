"""One session per USB connection. No replay after unplug or profile change."""
import os
import re
import select
import sys

PLACE = r'[a-zA-Z0-9-]{1,14},[0-9]{3,4},[0-9]{4,5}'
COMMAND = re.compile(
    r'(?:lang|usb|battery|anim|breath|eco|quiet|done|review|fail|release)=[01]'
    r'|bright=(?:[1-9][0-9]?|100)|wait=(?:30|60|120)|off=(?:60|300|600)'
    r'|(?:volume|city)=[0-2]|preview=[0-3]|theme=[0-8]|place=' + PLACE + r'|sync|permission|pair=(?:off|[0-9a-f]{8})'
)

def location(value):
    if not re.fullmatch(PLACE,value):
        return None
    name,x,y=value.split(',')
    if 300<=int(x)<=5400 and 7300<=int(y)<=13600:
        return dict(city=name,latitude=int(x)/100,longitude=int(y)/100)

class Controls:
    def __init__(self):
        self.session=os.urandom(8).hex()
        self.buf=b''
        self.active=False

    def poll(self):
        if not self.active or sys.stdin is None:
            return
        if b'\n' not in self.buf:
            if not select.select([sys.stdin],[],[],0)[0]:
                return
            self.buf+=os.read(sys.stdin.fileno(),1024)
        while b'\n' in self.buf:
            raw,self.buf=self.buf.split(b'\n',1)
            token,_,cmd=raw.decode('ascii','replace').partition(' ')
            if token==self.session and COMMAND.fullmatch(cmd):
                return cmd
        if len(self.buf)>256:
            self.buf=b''
