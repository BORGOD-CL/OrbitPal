import datetime
import sqlite3
import time
from collectors import collect_cron

def make_db():
    db = sqlite3.connect(":memory:")
    db.executescript("""
    CREATE TABLE scheduled_tasks (task_id TEXT, name TEXT, next_run_at INTEGER,
        last_run_status TEXT, deleted_at INTEGER);
    CREATE TABLE scheduled_task_run_logs (task_id TEXT, status TEXT, started_at INTEGER);
    """)
    return db

def test_collect_cron_counts_and_failed():
    db = make_db()
    now_ms = int(time.time() * 1000)
    day_start = int(datetime.datetime.now().replace(hour=0, minute=0, second=0, microsecond=0).timestamp() * 1000)
    db.execute("INSERT INTO scheduled_tasks VALUES ('t1','日报',?, 'completed', NULL)", (now_ms + 600_000,))
    db.execute("INSERT INTO scheduled_tasks VALUES ('t2','巡检',?, 'failed', NULL)", (now_ms + 900_000,))
    db.execute("INSERT INTO scheduled_tasks VALUES ('t3','已删',?, 'failed', 1)", (now_ms,))
    db.executemany("INSERT INTO scheduled_task_run_logs VALUES (?,?,?)", [
        ('t1', 'completed', day_start), ('t1', 'completed', day_start),
        ('t2', 'failed', day_start), ('t2', 'completed', day_start - 1),  # 昨天，不计
    ])
    cron = collect_cron(db)
    assert cron["today"] == {"ok": 2, "fail": 1}
    assert cron["failed"] == ["巡检"]
    assert cron["next"]["name"] == "日报"

def test_collect_cron_empty():
    cron = collect_cron(make_db())
    assert cron == {"today": {"ok": 0, "fail": 0}, "failed": [], "next": None}
def test_collect_today_done():
    import time
    from collectors import collect_today_done
    db = make_db()
    db.executescript("""
    CREATE TABLE chat_session_messages (session_id TEXT, role TEXT, status TEXT, updated_at INTEGER);
    CREATE TABLE chat_sessions (session_id TEXT, session_kind TEXT, deleted_at INTEGER, archived INTEGER);
    """)
    now = int(time.time() * 1000)
    db.execute("INSERT INTO chat_sessions VALUES ('s1','standard',NULL,0)")
    db.execute("INSERT INTO chat_sessions VALUES ('s2','standard',NULL,0)")
    db.execute("INSERT INTO chat_sessions VALUES ('s3','automation',NULL,0)")
    db.executemany("INSERT INTO chat_session_messages VALUES (?,?,?,?)", [
        ('s1','assistant','completed',now), ('s1','assistant','completed',now),
        ('s2','assistant','failed',now), ('s3','assistant','completed',now),
        ('s2','assistant','completed',now-86400_000)])
    assert collect_today_done(db) == 1
