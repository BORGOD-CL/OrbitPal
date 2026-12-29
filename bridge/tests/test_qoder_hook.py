import json,time
import qoder_local as q
from qoder_hook import send,normalize,config
from frame import HooksState
from hooks_server import start_hooks_server

def test_minimal():
    data=normalize(dict(hook_event_name='UserPromptSubmit',session_id='example-test',prompt='PRIVATE',transcript_path='PRIVATE'))
    assert set(data)=={'state','slot'} and 'PRIVATE' not in str(data) and 'example-test' not in str(data)
    assert normalize({'hook_event_name':'Other'}) is None
    assert 'PermissionRequest' in config()['hooks']

def test_concurrent(tmp_path,monkeypatch):
    monkeypatch.setattr(q,'DB_PATH',tmp_path/'missing')
    h=HooksState()
    s=start_hooks_server(h,0)
    def emit(sid,event):send(dict(hook_event_name=event,session_id=sid),s.server_port)
    try:
        emit('A','UserPromptSubmit');emit('B','PreToolUse')
        assert q.sample(h)==dict(state='running',active=2)
        emit('A','PermissionRequest');assert q.sample(h)==dict(state='awaiting',active=1)
        emit('B','Stop');assert h.snapshot()==('awaiting',0)
        emit('A','StopFailure');assert h.snapshot()==('error',0)
        emit('A','SessionEnd');assert h.snapshot()==('idle',0)
        emit('C','UserPromptSubmit')
        monkeypatch.setattr(time,'monotonic',lambda:1e15)
        assert h.snapshot()==('idle',0)
    finally:s.shutdown();s.server_close()
