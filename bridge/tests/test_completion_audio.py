import io,json,select
from types import SimpleNamespace
import pytest
import talk

def test_completion_tone():
    c=talk.CompletionTone()
    def step(now,state,done,blocked=False):
        return c.update(dict(state=state,done=done),now,blocked)
    assert not step(0,'idle',9)
    assert not step(3,'running',9)
    assert step(6,'idle',10)
    assert not step(9,'running',10)
    assert not step(12,'idle',11)
    assert not step(18,'running',11)
    assert not step(21,'idle',12,True)
    assert not step(24,'running',12)
    assert not step(27,'idle',12)
    assert not step(30,'running',12)
    assert not step(60,'idle',13)
    assert not step(63,'running',13)
    assert not step(66,'idle',0)

@pytest.mark.parametrize('terminal,command',[(b'DISCONNECT','cancel'),(b'NATIVE_END','finish'),(b'NATIVE_CANCEL','cancel'),(b'PTT_CANCEL','cancel')])
def test_native_protocol(monkeypatch,terminal,command):
    actions=[]
    class Helper:
        def __init__(self,*args,**kwargs):
            assert '--native' in args[0]
            self.stdout=io.StringIO('native\n')
            self.stdin=io.StringIO()
        def communicate(self,text,timeout):
            actions.append(text.strip())
            return 'closed',''
        def wait(self,*args):pass
    class Port:
        in_waiting=32
        lines=iter([b'NATIVE_CAP\nPTT_BEGIN\n', b'NATIVE_LIVE\n',terminal+b'\n'])
        def read(self,n):
            line=next(self.lines)
            if line==b'DISCONNECT\n':raise talk.serial.SerialException('unplugged')
            return line
        def write(self,data):
            actions.append(json.loads(data)['ptt'])
            return len(data)
    monkeypatch.setattr(select,'select',lambda *a:([1],[],[]))
    monkeypatch.setattr(talk.subprocess,'Popen',Helper)
    with pytest.raises(talk.NativeDisconnect if terminal==b"DISCONNECT" else StopIteration):
        talk.listen(Port(),'codex',None,lambda:dict(state='idle'),SimpleNamespace(payload=None),native=True)
    expected=['ready','native',command]
    if terminal!=b'DISCONNECT':expected.append('ready')
    assert actions==expected


def test_monitor_private(capsys):
    stats=dict(state='running',active=1,done=0,title='do not log',session_id='private')
    read=talk.monitor(lambda:stats)
    assert read()==read()==stats
    stats.update(state='idle',active=0,done=1)
    read()
    out=capsys.readouterr().out
    assert out.count('Agent state=')==2
    assert 'do not log' not in out and 'private' not in out

def test_cues_independent_and_suppressed():
    tone=talk.CompletionTone()
    def event(t,state,blocked=False):
        return tone.update(dict(state=state,done=2),t,blocked)
    assert event(0,'running') is None
    assert event(3,'awaiting')=='review'
    assert event(6,'awaiting') is None
    assert event(9,'error')=='failed'
    assert event(12,'running') is None
    assert event(15,'awaiting',True) is None
    assert event(18,'awaiting') is None
    assert event(30,'error') is None

def test_review_hook():
    from frame import HooksState
    from codex_hook import notify,normalize
    from hooks_server import start_hooks_server
    hooks=HooksState()
    server=start_hooks_server(hooks,0)
    read=talk.with_review(lambda:dict(state='running',active=1),hooks)
    try:
        event=dict(hook_event_name='PermissionRequest',session_id='private',tool_input='secret')
        data=normalize(event)
        assert set(data)=={'state','slot'} and 'private' not in str(data)
        notify(event,server.server_port)
        assert read()['state']=='awaiting'
        notify(dict(event,hook_event_name='PostToolUse'),server.server_port)
        assert read()['state']=='running'
    finally:
        server.shutdown()
        server.server_close()

def test_failure_is_not_user_cancel(tmp_path):
    from codex_local import Counter,dt,TZ
    now=dt.datetime.now(TZ)
    folder=tmp_path/now.strftime('%Y/%m/%d')
    folder.mkdir(parents=True)
    path=folder/'rollout-test.jsonl'
    counter=Counter(tmp_path)
    for kind,state in [('task_started','running'),('task_failed','error'),
                       ('task_started','running'),('turn_aborted','idle')]:
        with path.open('a') as f:
            f.write(json.dumps(dict(timestamp=now.isoformat(),type='event_msg',
                                    payload={'type':kind}),separators=(',',':'))+'\n')
        assert counter.scan()['state']==state
