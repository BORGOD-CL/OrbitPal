"""USB-only display adapter. Reads normalized state snapshots from stdin. No logs, credentials or titles."""
import re
import argparse, datetime, json, sys
from serial_push import SerialPusher
from weather7 import Weather

def frame(platform, snapshot, seq):
    if platform not in ("codex","qoder"): raise ValueError("Unknown platform")
    state=snapshot["state"]
    if state not in ("idle","running","awaiting","error"): raise ValueError("Invalid state")
    def count(key, maximum):
        value=snapshot.get(key,0)
        if type(value) is not int or not 0<=value<=maximum: raise ValueError(key)
        return value
    extra={}
    if 'tasks' in snapshot and (platform=='codex' or snapshot.get('task_source')=='qoder'):
        packed=[]
        for number,code,seconds,alias in snapshot['tasks'][:8]:
            if type(number)!=int or not 1<=number<=99999 or type(seconds)!=int or not 0<=seconds<=359999:
                continue
            if code not in ('R','W','F','C','D'):continue
            if not isinstance(alias,str) or not re.fullmatch('[A-Za-z0-9 _-]{1,12}',alias):alias=''
            packed.append(f'{number},{code},{seconds},{alias}')
        extra['tasks']=';'.join(packed)
    return dict(schema=1,**extra, frame_id=seq, generated_at=datetime.datetime.now().astimezone().isoformat(timespec="seconds"),
                cron={"today":{"fail":count("failed",255)}},
                **{platform:dict(state=state, active_sessions=[{"state":"running"} for _ in range(count("active",8))],
                                 today_done=count("done",65535))})

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform",choices=["codex","qoder"])
    parser.add_argument("--port",help="Exact application CDC device")
    parser.add_argument("--dry-run",action="store_true")
    args=parser.parse_args()
    if not args.port and not args.dry_run: parser.error("Select a CDC port with --port")
    p=SerialPusher(args.port)
    weather=Weather() if not args.dry_run else None
    for seq,line in enumerate(sys.stdin,1):
        f=frame(args.platform,json.loads(line),seq)
        if weather: weather.attach(f)
        if args.dry_run: print(json.dumps(f))
        elif not p.push(f): sys.exit("USB write failed")
if __name__=="__main__":
    main()
