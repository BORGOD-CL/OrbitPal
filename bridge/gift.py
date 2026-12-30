"""Personalize one board via USB. Never print names or greeting text."""
import argparse
import json
from pathlib import Path
import re
import time

import serial
from serial.tools.list_ports import comports
from serial_push import encode_usb
from watch_usb import frame


def packet(city, lines):
    if city not in ('Beijing','Hangzhou'):
        raise ValueError('Expected Beijing or Hangzhou')
    if not isinstance(lines,list) or len(lines)!=2 or not all(isinstance(x,str) for x in lines):
        raise ValueError('Provide two lines')
    if lines != ['','']:
        if not all(re.fullmatch('[一-龥]{4}',x) for x in lines):
            raise ValueError('Each line must contain four Chinese characters')
        if any(len(c.encode('gb2312','ignore'))!=2 for c in ''.join(lines)):
            raise ValueError('Gift requires extra font glyphs')
    return city[0]+''.join(lines)


def validate(rows):
    if not isinstance(rows,list) or not rows:
        raise ValueError('Expected a nonempty JSON list')
    gifts=[packet(r['city'],r['lines']) for r in rows]
    wishes=[g[1:] for g in gifts if len(g)>1]
    if len(wishes)!=len(set(wishes)):
        raise ValueError('Duplicate greetings')
    return gifts


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('file',type=Path)
    ap.add_argument('--slot',type=int,help='Recipient number starting at 1')
    ap.add_argument('--platform',choices=['codex','qoder'])
    ap.add_argument('--write',metavar='USB_SERIAL')
    args=ap.parse_args()
    gifts=validate(json.loads(args.file.read_text()))
    print(len(gifts),'profiles;',sum(len(g)>1 for g in gifts),'greetings ready')
    if not args.write:return
    if not args.platform or not args.slot or not 1<=args.slot<=len(gifts):
        ap.error('Select platform and a valid recipient slot')
    gift=gifts[args.slot-1]
    if len(gift)==1:ap.error('Missing greeting; no changes made')
    ports=[p for p in comports() if p.vid==0x303a and p.serial_number==args.write
           and 'ESP32-S3-DevKitC' in (p.description or '')]
    if len(ports)!=1:ap.error('Expected one matching application port')
    message=frame(args.platform,dict(state='idle'),1)
    message['gift']=gift
    with serial.Serial(ports[0].device,115200,timeout=.2,write_timeout=1,exclusive=True) as port:
        time.sleep(.4)
        port.reset_input_buffer()
        port.write(encode_usb(message))
        deadline=time.monotonic()+5
        while time.monotonic()<deadline:
            reply=port.readline().strip()
            if reply==b'GIFT ok=1':
                print('Gift saved. Check city override and preview the celebration.')
                return
            if reply==b'GIFT ok=0':break
    raise SystemExit('No successful acknowledgement. Check firmware and verify before handing over.')


if __name__=='__main__':
    main()
