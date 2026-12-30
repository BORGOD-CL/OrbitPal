import datetime
import json
import sqlite3
import time
import urllib.request
import urllib.error
import pytest

import qoder_local as q
from frame import HooksState
from hooks_server import start_hooks_server
from qoder_hook import send, slot_id, normalize
from watch_usb import frame


def test_events_without_database(monkeypatch,tmp_path):
    monkeypatch.setattr(q,'DB_PATH',tmp_path/'missing')
    h=HooksState()
    srv=start_hooks_server(h,0)
    def emit(event,sid):
        send(dict(hook_event_name='QueryEnd',reason=event,session_id=sid) if event in ('end_turn','error','abort') else dict(hook_event_name=event,session_id=sid),srv.server_port)
    try:
        emit('end_turn','A')
        emit('end_turn','A')
        emit('abort','B')
        emit('error','C')
        assert q.sample(h)==dict(state='error',done=1)
        emit('UserPromptSubmit','C')
        emit('end_turn','C')
        assert q.sample(h)==dict(state='idle',done=2)
        h._day=datetime.date.today()-datetime.timedelta(days=1)
        assert q.sample(h)==dict(state='idle')
        for payload in [dict(state='running',completed=True,slot=slot_id('a')),
                        dict(state='idle',completed=True),dict(state='idle',completed='true')]:
            with pytest.raises(urllib.error.HTTPError) as error:
                urllib.request.urlopen(f'http://127.0.0.1:{srv.server_port}/event',
                                       json.dumps(payload).encode(),timeout=2)
            assert error.value.code==400
    finally:
        srv.shutdown()
        srv.server_close()


def test_partial_database_merge(monkeypatch,tmp_path):
    path=tmp_path/'q.db'
    monkeypatch.setattr(q,'DB_PATH',path)
    db=sqlite3.connect(path)
    db.executescript("""
    CREATE TABLE chat_sessions(session_id TEXT,session_kind TEXT,deleted_at INTEGER,archived INTEGER);
    CREATE TABLE chat_session_active_turns(session_id TEXT,observed_at INTEGER);
    INSERT INTO chat_sessions VALUES ('A','standard',NULL,0),('B','standard',NULL,0);
    """)
    db.executemany('INSERT INTO chat_session_active_turns VALUES (?,?)',
                   [(sid,int(time.time()*1000)) for sid in 'AAB'])
    db.commit()
    db.close()
    h=HooksState()
    h.event('running',slot_id('A'))
    h.event('running',slot_id('C'))
    assert q.sample(h)==dict(state='running',active=3)
    h.event('awaiting',slot_id('A'))
    assert q.sample(h)==dict(state='awaiting',active=2)
    h.event('idle',slot_id('B'),True)
    assert q.sample(h)==dict(state='awaiting',active=1,done=1)
    for i in range(15):
        h.event('running',slot_id(str(i)))
    assert len(frame('qoder',q.sample(h),1)['qoder']['active_sessions'])==8


def test_failure_recovery_and_expiry(monkeypatch):
    for name in ('PermissionDenied','PostToolUseFailure'):
        info=normalize(dict(hook_event_name=name,session_id='X',error='sensitive'))
        assert info==dict(state='running',slot=slot_id('X'))
    h=HooksState()
    monkeypatch.setattr(time,'monotonic',lambda:100)
    h.event('idle',slot_id('X'))
    assert h.summary([slot_id('X')])==('idle',0,0)
    monkeypatch.setattr(time,'monotonic',lambda:131)
    assert h.summary([slot_id('X')])==('running',1,0)


def test_hook_command_to_usb(monkeypatch,tmp_path):
    import subprocess
    import sys
    from pathlib import Path
    import qoder_hook
    from serial_push import encode_usb

    monkeypatch.setattr(q,'DB_PATH',tmp_path/'absent')
    h=HooksState()
    srv=start_hooks_server(h,0)
    # Use a private ephemeral test port. Do not disturb a running bridge.
    program="""import json,sys,qoder_hook
qoder_hook.send(json.load(sys.stdin),int(sys.argv[1]))
"""
    try:
        for name,state in [('UserPromptSubmit','running'),('PermissionRequest','awaiting'),
                           ('PermissionDenied','running'),('PostToolUse','running'),('Stop','running'),('QueryEnd','idle')]:
            payload=dict(hook_event_name=name,reason='end_turn',session_id='private-session',
                         last_assistant_message='secret answer',prompt='secret prompt')
            r=subprocess.run([sys.executable,'-c',program,str(srv.server_port)],
                             cwd=Path(qoder_hook.__file__).parent,
                             input=json.dumps(payload),capture_output=True,
                             text=True,check=True,timeout=5)
            assert r.stdout==r.stderr==''
            msg=frame('qoder',q.sample(h),1)
            assert msg['qoder']['state']==state
            wire=encode_usb(msg)
            assert all(k not in wire for k in (b'private-session',b'secret',slot_id('private-session').encode()))
        assert msg['qoder']['today_done']==1
    finally:
        srv.shutdown()
        srv.server_close()
