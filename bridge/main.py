"""Qoder AMOLED Watch 桥接。M2：hooks + cron → USB 串口。只读，不写 Qoder。"""
import json
from weather7 import Weather
import time
from collectors import open_ro, collect_cron, collect_sessions, collect_today_done
from frame import HooksState, build_frame
from hooks_server import start_hooks_server
from serial_push import SerialPusher
from wifi_server import StateHolder, start_wifi_server
from ble_central import BleCentral

PUSH_INTERVAL = 5.0
POLL_INTERVAL = 10.0

def load_meta():
    import pathlib
    cfg = pathlib.Path(__file__).parent / "config.json"
    base = {"owner": "BSI", "serial": "BSI-2027-000", "fw_version": "0.1.0", "team": ["BSI"], "token": ""}
    if cfg.exists():
        try:
            base.update({k: v for k, v in json.loads(cfg.read_text()).items()
                         if k in ("owner", "serial", "team", "token")})
        except Exception as e:
            print("config.json parse failed:", e)
    return base

def main():
    hooks = HooksState()
    start_hooks_server(hooks)
    pusher = SerialPusher()
    meta = load_meta()
    holder = StateHolder()
    weather=Weather()
    start_wifi_server(holder)          # M3 WiFi 端点 :18787 + mDNS
    BleCentral(holder).start()         # M3 BLE central 扫描推帧
    seq = 0
    cron = None
    sessions = None
    today_done = 0
    last_poll = 0.0
    last_push = 0.0
    last_state = None
    print("bridge up: hooks :18788, serial auto-detect")
    while True:
        now = time.time()
        if now - last_poll >= POLL_INTERVAL:
            last_poll = now
            try:
                db = open_ro()
                cron = collect_cron(db)
                sessions = collect_sessions(db)
                today_done = collect_today_done(db)
                db.close()
            except Exception as e:
                print("sqlite poll failed:", e)
        state = hooks.current()
        if now - last_push >= PUSH_INTERVAL or state != last_state:
            last_push = now
            last_state = state
            seq += 1
            frame = build_frame(hooks, cron, seq, sessions=sessions, meta=meta, today_done=today_done)
            weather.attach(frame)
            holder.set(frame, meta.get("token", ""))
            if pusher.push(frame):
                print("push", seq, state)
        time.sleep(0.2)

if __name__ == "__main__":
    main()