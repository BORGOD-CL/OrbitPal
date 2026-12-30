import sqlite3
import qoder_local as q
from qoder_hook import slot_id
from watch_usb import frame

def test_desktop_cards(tmp_path,monkeypatch):
    path=tmp_path/'main.sqlite'
    monkeypatch.setattr(q,'DB_PATH',path)
    now=[1760000000]
    monkeypatch.setattr(q.time,'time',lambda:now[0])
    with sqlite3.connect(path) as db:
        db.executescript("""
        CREATE TABLE chat_sessions(session_id TEXT,session_kind TEXT,archived INTEGER,deleted_at INTEGER);
        CREATE TABLE chat_session_active_turns(session_id TEXT,observed_at INTEGER);
        INSERT INTO chat_sessions VALUES('private','standard',0,NULL),('old','standard',1,NULL);
        INSERT INTO chat_session_active_turns VALUES('private',1759999995000),('old',1759999996000);
        """)
    hooks=q.HooksState()
    tasks=q.DesktopTasks(hooks)
    assert tasks.snapshot()['tasks']==[(1,'R',5,'')]
    hooks.event('awaiting',slot_id('private'))
    now[0]+=3
    msg=frame('qoder',tasks.snapshot(),1)
    assert msg['tasks']=='1,W,8,' and 'private' not in str(msg)
    hooks.event('idle',slot_id('private'),completed=True)
    assert tasks.snapshot()['tasks']==[(1,'D',8,'')]
    now[0]+=6
    assert tasks.snapshot()['tasks'][0][2]==8

def test_hook_only(tmp_path,monkeypatch):
    monkeypatch.setattr(q,'DB_PATH',tmp_path/'missing')
    h=q.HooksState()
    tracker=q.DesktopTasks(h)
    for i in range(12):h.event('running',slot_id(str(i)))
    h.event('awaiting',slot_id('11'))
    cards=tracker.snapshot()['tasks']
    assert len(cards)==8 and cards[0][1]=='W'
