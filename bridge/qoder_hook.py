"""Qoder command hook: no stdout, no permission decisions, no transcript or prompt forwarding."""
import sys,json,http.client,hashlib,shlex
from pathlib import Path
# Desktop 0.6.12 emits Stop before QueryEnd and skips Stop on abort.
# Individual tool failures may be retried by the agent.
EVENTS={'UserPromptSubmit':'running','PreToolUse':'running','PostToolUse':'running',
        'PermissionRequest':'awaiting','Elicitation':'awaiting','ElicitationResult':'running',
        'PermissionDenied':'running','PostToolUseFailure':'running','QueryEnd':None}
OUTCOMES={'end_turn':'idle','abort':'cancelled','error':'error',
          'max_turns':'error','repeated_tool_call_denied':'error'}
def slot_id(sid):
    return hashlib.sha256(sid.encode()).hexdigest()[:16]

def normalize(event):
    name=event.get('hook_event_name')
    state=OUTCOMES.get(event.get('reason')) if name=='QueryEnd' else EVENTS.get(name)
    # Desktop's clickable question is a tool call, distinct from Elicitation.
    if name=='PreToolUse' and event.get('tool_name')=='AskUserQuestion':
        state='awaiting'
    sid=event.get('session_id')
    if not state or not isinstance(sid,str) or not sid:return None
    data={'state':state,'slot':slot_id(sid)}
    request=event.get('request_set_id')
    if name in ('UserPromptSubmit','QueryEnd') and isinstance(request,str) and request:
        data['turn']=slot_id(request)
    if name=='QueryEnd' and state=='idle':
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
    return {'hooks':{e:[{'hooks':[{'type':'command','command':cmd,'timeout':3}]}] for e in EVENTS}}

if __name__=='__main__':
    if sys.argv[1:]==['--config']:
        print(json.dumps(config(),ensure_ascii=False,indent=2))
    else:
        try:send(json.loads(sys.stdin.buffer.read(1048577)))
        except Exception:pass  # An unplugged watch must never block the IDE.
