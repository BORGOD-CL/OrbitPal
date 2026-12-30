from task_titles import compact,index_titles
from watch_usb import frame
import sqlite3,time
import qoder_local as q


def test_display_titles(tmp_path):
    assert compact('🎙声波动画优化和测试')=='声波动画优化'
    assert compact('GitHub / 更新')=='GitHub 更新'
    assert compact('📌')==''
    path=tmp_path/'index'
    path.write_text('{"id":"a","thread_name":"before"}\n{"id":"a","thread_name":"录音"}\n{"id":')
    assert index_titles(path,{'a'})=={'a':'录音'}
    rows=[(i,'R',1,'整理测试报告') for i in (1,2)]
    assert frame('codex',dict(state='running',tasks=rows),1)['tasks']=='1,R,1,整理测试报告;2,R,1,整理测试报-2'


def test_desktop_title_and_privacy(tmp_path,monkeypatch):
    path=tmp_path/'desktop.sqlite'
    monkeypatch.setattr(q,'DB_PATH',path)
    with sqlite3.connect(path) as db:
        db.executescript("""
        CREATE TABLE chat_sessions(session_id TEXT,session_kind TEXT,archived INTEGER,deleted_at INTEGER,title TEXT);
        CREATE TABLE chat_session_active_turns(session_id TEXT,observed_at INTEGER);
        INSERT INTO chat_sessions VALUES('s','standard',0,NULL,'检查录音');
        """)
        db.execute("INSERT INTO chat_session_active_turns VALUES('s',?)",(int(time.time()*1000),))
    assert q.DesktopTasks(q.HooksState()).snapshot()['tasks'][0][3]=='检查录音'
    assert q.DesktopTasks(q.HooksState(),anonymous=True).snapshot()['tasks'][0][3]==''
