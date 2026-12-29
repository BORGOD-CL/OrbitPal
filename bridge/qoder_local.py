"""USB only. Listen for normalized events from a local Qoder integration."""
from contextlib import closing
import argparse,time
from frame import HooksState
from hooks_server import start_hooks_server
from watch_usb import frame
from weather7 import Weather
from serial_push import SerialPusher
from collectors import open_ro,DB_PATH,collect_cron,collect_today_done,collect_sessions

def sample(hooks):
    event,count=hooks.snapshot()
    stats=dict(state=event)
    if DB_PATH.exists():
        try:
            with closing(open_ro()) as db:
                stats["active"]=sum(s['state']=='running' for s in collect_sessions(db))
                stats["done"]=min(65535,collect_today_done(db))
                stats["failed"]=min(255,collect_cron(db)['today']['fail'])
                if stats['active'] and event=='idle':stats['state']='running'
        except Exception as e: print("Qoder local data unavailable:",type(e).__name__)
    if count:stats['active']=max(count,stats.get('active',0))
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
