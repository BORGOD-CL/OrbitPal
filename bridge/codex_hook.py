"""Optional notification-only Codex hook. No approval decisions or input logging."""
import hashlib
import http.client
import json
from pathlib import Path
import shlex
import sys

EVENTS = {"PermissionRequest":"awaiting", "PostToolUse":"idle",
          "UserPromptSubmit":"idle", "Stop":"idle", "Interrupt":"idle"}

def normalize(event):
    sid=event.get("session_id")
    state=EVENTS.get(event.get("hook_event_name"))
    if not state or not isinstance(sid,str) or not sid:
        return None
    return dict(slot=hashlib.sha256(sid.encode()).hexdigest()[:16],state=state)

def notify(event,port=18789):
    payload=normalize(event)
    if not payload:
        return
    conn=http.client.HTTPConnection("127.0.0.1",port,timeout=.2)
    try:
        conn.request("POST","/event",json.dumps(payload),{"Content-Type":"application/json"})
        conn.getresponse().read(16)
    finally:
        conn.close()

if __name__=="__main__":
    if sys.argv[1:]==["--config"]:
        command=shlex.join([sys.executable,str(Path(__file__).resolve())])
        print(json.dumps({"hooks":{e:[{"hooks":[{"type":"command","command":command}]}]
                                    for e in EVENTS}},indent=2))
    else:
        try:
            notify(json.loads(sys.stdin.buffer.read(1048576)))
        except Exception:
            pass
