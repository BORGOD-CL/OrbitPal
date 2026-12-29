"""Qoder command hook: no stdout, no permission decisions, no transcript or prompt forwarding."""
import sys,json,http.client,hashlib,shlex
from pathlib import Path
EVENTS={'UserPromptSubmit':'running','PreToolUse':'running','PostToolUse':'running',
        'PermissionRequest':'awaiting','PermissionDenied':'error','PostToolUseFailure':'error','Stop':'idle','StopFailure':'error','SessionEnd':'idle'}

def slot_id(sid):
    return hashlib.sha256(sid.encode()).hexdigest()[:16]

def normalize(event):
    state=EVENTS.get(event.get('hook_event_name'))
    sid=event.get('session_id')
    if not state or not isinstance(sid,str) or not sid:return None
    data={'state':state,'slot':slot_id(sid)}
    if event['hook_event_name']=='Stop':
        data['completed']=True
    return data

def send(event,port=18788):
    data=normalize(event)
    if not data:return
    conn=http.client.HTTPConnection('127.0.0.1',port,timeout=.25)
    try:
        conn.request('POST','/event',json.dumps(data),{'Content-Type':'application/json'})
        conn.getresponse().read(16)
    finally:conn.close()

def config():
    cmd=shlex.join([sys.executable,str(Path(__file__).resolve())])
    return {'hooks':{e:[{'hooks':[{'type':'command','command':cmd}]}] for e in EVENTS}}

if __name__=='__main__':
    if sys.argv[1:]==['--config']:
        print(json.dumps(config(),ensure_ascii=False,indent=2))
    else:
        try:send(json.loads(sys.stdin.buffer.read(1048577)))
        except Exception:pass  # An unplugged watch must never block the IDE.
