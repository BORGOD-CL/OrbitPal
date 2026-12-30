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
        send(dict(hook_event_name='QueryEnd',session_id='B',reason='end_turn'),s.server_port);assert h.snapshot()==('awaiting',0)
        send(dict(hook_event_name='QueryEnd',session_id='A',reason='error'),s.server_port);assert h.snapshot()==('error',0)
        send(dict(hook_event_name='QueryEnd',session_id='A',reason='abort'),s.server_port);assert h.snapshot()==('idle',0)
        emit('C','UserPromptSubmit')
        monkeypatch.setattr(time,'monotonic',lambda:1e15)
        assert h.snapshot()==('idle',0)
    finally:s.shutdown();s.server_close()

def test_desktop_0612_outcomes(monkeypatch,tmp_path):
    monkeypatch.setattr(q,'DB_PATH',tmp_path/'missing')
    h=HooksState()
    srv=start_hooks_server(h,0)
    tracker=q.DesktopTasks(h)
    def emit(name,turn,reason=None):
        send(dict(hook_event_name=name,session_id='sample',request_set_id=turn,reason=reason),srv.server_port)
        return tracker.snapshot()['tasks'][0][1]
    try:
        assert emit('UserPromptSubmit','first')=='R'
        assert emit('Elicitation','first')=='W'
        assert emit('ElicitationResult','first')=='R'
        assert emit('PostToolUseFailure','first')=='R'
        assert emit('Stop','first')=='R'
        assert emit('QueryEnd','first','end_turn')=='D'
        assert emit('UserPromptSubmit','second')=='R'
        assert emit('QueryEnd','first','end_turn')=='R'
        assert emit('QueryEnd','second','abort')=='C'
        assert emit('UserPromptSubmit','third')=='R'
        assert emit('QueryEnd','third','error')=='F'
        assert h.summary()[2]==1
    finally:
        srv.shutdown()
        srv.server_close()

def test_only_normalized_fields():
    event=dict(hook_event_name='QueryEnd',session_id='private',request_set_id='secret',
               reason='abort',tool_input='secret',prompt='secret')
    data=normalize(event)
    assert set(data)=={'state','slot','turn'} and data['state']=='cancelled'
    assert 'private' not in str(data) and 'secret' not in str(data)
    assert normalize(dict(event,reason='unknown')) is None


def test_clickable_question(monkeypatch,tmp_path):
    from watch_usb import frame
    monkeypatch.setattr(q,'DB_PATH',tmp_path/'missing')
    h=HooksState()
    server=start_hooks_server(h,0)
    tracker=q.DesktopTasks(h)
    def emit(name,tool):
        event=dict(hook_event_name=name,tool_name=tool,session_id='fixture',
                   tool_input={'questions':['private']},tool_response='private')
        assert set(normalize(event))=={'state','slot'}
        send(event,server.server_port)
        return frame('qoder',tracker.snapshot(),1)
    try:
        assert emit('PreToolUse','Read')['qoder']['state']=='running'
        waiting=emit('PreToolUse','AskUserQuestion')
        assert waiting['qoder']['state']=='awaiting'
        assert waiting['tasks'].startswith('1,W,') and h.waiting_slots()
        resumed=emit('PostToolUse','AskUserQuestion')
        assert resumed['qoder']['state']=='running'
        assert resumed['tasks'].startswith('1,R,') and not h.waiting_slots()
        emit('PreToolUse','AskUserQuestion')
        assert emit('PostToolUseFailure','AskUserQuestion')['qoder']['state']=='running'
        emit('PreToolUse','AskUserQuestion')
        send(dict(hook_event_name='QueryEnd',session_id='fixture',reason='abort'),server.server_port)
        assert tracker.snapshot()['tasks'][0][1]=='C' and not h.waiting_slots()
    finally:
        server.shutdown()
        server.server_close()
