"""USB-only display adapter. Reads normalized state snapshots from stdin. No logs, credentials or titles."""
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
    return dict(schema=1, frame_id=seq, generated_at=datetime.datetime.now().astimezone().isoformat(timespec="seconds"),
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
