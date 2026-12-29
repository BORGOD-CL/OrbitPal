import time
from collectors import collect_sessions
from frame import HooksState, build_frame

def make_db():
    import sqlite3
    db = sqlite3.connect(":memory:")
    db.executescript("""
    CREATE TABLE chat_sessions (session_id TEXT, title TEXT, session_kind TEXT,
        archived INTEGER, deleted_at INTEGER);
    CREATE TABLE chat_session_active_turns (session_id TEXT, turn_id TEXT, observed_at INTEGER);
    """)
    return db

def test_sessions_running_quiet_and_filters():
    db = make_db()
    now = int(time.time() * 1000)
    db.executemany("INSERT INTO chat_sessions VALUES (?,?,?,?,?)", [
        ('s1', '活跃会话', 'standard', 0, None),
        ('s2', '静默会话', 'standard', 0, None),
        ('s3', 'cron自动化', 'automationExecution', 0, None),
        ('s4', '已删会话', 'standard', 0, 1),
        ('s5', '已归档', 'standard', 1, None),
    ])
    db.executemany("INSERT INTO chat_session_active_turns VALUES (?,?,?)", [
        ('s1', 't1', now - 10_000),      # 10s 前 → running
        ('s2', 't2', now - 700_000),     # 11.7min 前 → quiet
        ('s3', 't3', now - 5_000),       # automation 排除
        ('s4', 't4', now - 5_000),       # deleted 排除
        ('s5', 't5', now - 5_000),       # archived 排除
    ])
    ss = collect_sessions(db, now_ms=now)
    assert ss == [{"title": "活跃会话", "state": "running"},
                  {"title": "静默会话", "state": "quiet"}]

def test_sessions_cap8_and_order():
    db = make_db()
    now = int(time.time() * 1000)
    for i in range(10):
        db.execute("INSERT INTO chat_sessions VALUES (?,?,?,?,?)",
                   (f's{i}', f'会话{i}', 'standard', 0, None))
        db.execute("INSERT INTO chat_session_active_turns VALUES (?,?,?)",
                   (f's{i}', f't{i}', now - i * 1000))
    ss = collect_sessions(db, now_ms=now)
    assert len(ss) == 8
    assert ss[0]["title"] == "会话0"   # observed_at 降序

def test_sessions_empty():
    assert collect_sessions(make_db()) == []

def test_frame_carries_sessions():
    ss = [{"title": "x", "state": "running"}]
    f = build_frame(HooksState(), None, seq=1, sessions=ss)
    assert f["qoder"]["active_sessions"] == ss
    f2 = build_frame(HooksState(), None, seq=1)
    assert f2["qoder"]["active_sessions"] == []