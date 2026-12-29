"""Qoder main.sqlite 只读采集。绝不写入。"""
import datetime
import sqlite3
import time
from pathlib import Path

DB_PATH = Path.home() / "Library/Application Support/com.qoder.app.stable/main.sqlite"

def open_ro(path=DB_PATH):
    return sqlite3.connect(f"file:{path}?mode=ro", uri=True, timeout=2)

def collect_cron(db):
    today0 = int(datetime.datetime.now().replace(
        hour=0, minute=0, second=0, microsecond=0).timestamp() * 1000)
    ok = db.execute(
        "SELECT COUNT(*) FROM scheduled_task_run_logs WHERE status='completed' AND started_at>=?",
        (today0,)).fetchone()[0]
    fail = db.execute(
        "SELECT COUNT(*) FROM scheduled_task_run_logs WHERE status='failed' AND started_at>=?",
        (today0,)).fetchone()[0]
    failed = [r[0] for r in db.execute(
        "SELECT name FROM scheduled_tasks WHERE deleted_at IS NULL AND last_run_status='failed'")]
    nxt = db.execute(
        "SELECT name, next_run_at FROM scheduled_tasks WHERE deleted_at IS NULL "
        "AND next_run_at IS NOT NULL ORDER BY next_run_at LIMIT 1").fetchone()
    return {"today": {"ok": ok, "fail": fail}, "failed": failed,
            "next": {"name": nxt[0], "at": nxt[1]} if nxt else None}

SESSION_ACTIVE_TTL_MS = 600_000  # observed_at 按 turn 事件更新非连续：10min 无活动才判静默
SESSION_CAP = 8

def collect_sessions(db, now_ms=None):
    """有 open turn 的真人会话（standard，排除 automation/cron、已删、已归档）。
    state: running=10min 内有活动；quiet=turn 开着但 10min 静默（疑似等待，不下断言）。"""
    now = now_ms if now_ms is not None else int(time.time() * 1000)
    rows = db.execute(
        "SELECT s.title, a.observed_at FROM chat_session_active_turns a "
        "JOIN chat_sessions s USING(session_id) "
        "WHERE s.deleted_at IS NULL AND s.archived=0 AND s.session_kind='standard' "
        "ORDER BY a.observed_at DESC LIMIT ?", (SESSION_CAP,)).fetchall()
    return [{"title": t, "state": "running" if now - obs <= SESSION_ACTIVE_TTL_MS else "quiet"}
            for t, obs in rows]
def collect_today_done(db, now_ms=None):
    """今日累计完成会话数：standard 会话中 assistant 消息 status=completed 且 updated_at 在今日。"""
    import datetime as _dt
    today0 = int(_dt.datetime.now().replace(
        hour=0, minute=0, second=0, microsecond=0).timestamp() * 1000)
    return db.execute(
        "SELECT COUNT(DISTINCT m.session_id) FROM chat_session_messages m "
        "JOIN chat_sessions s USING(session_id) "
        "WHERE m.role='assistant' AND m.status='completed' AND m.updated_at>=? "
        "AND s.deleted_at IS NULL AND s.session_kind='standard'", (today0,)).fetchone()[0]
