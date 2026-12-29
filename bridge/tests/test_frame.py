import datetime
from frame import HooksState, build_frame

def test_fresh_awaiting():
    h = HooksState()
    h.update("awaiting")
    f = build_frame(h, {"today": {"ok": 0, "fail": 0}, "failed": [], "next": None}, seq=7)
    assert f["qoder"]["state"] == "awaiting"
    assert f["frame_id"] == 7
    assert f["schema"] == 1
    assert f["weather"]["stale"] is True   # M3 前占位
    assert f["calendar"]["stale"] is True

def test_stale_hook_falls_idle():
    h = HooksState()
    h.update("running")
    h._last = datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(seconds=31)
    f = build_frame(h, None, seq=1)
    assert f["qoder"]["state"] == "idle"

def test_cron_failure_keeps_idle_ring_badge_only():
    # 项目 2026-12-28 裁定：环跟实时会话；cron 失败挂徽章不染红环
    h = HooksState()
    cron = {"today": {"ok": 3, "fail": 1}, "failed": ["巡检"], "next": None}
    f = build_frame(h, cron, seq=1)
    assert f["qoder"]["state"] == "idle"
    assert f["cron"]["today"]["fail"] == 1  # 徽章数据源保留

def test_sessions_only_running_counted():
    # 项目 裁定：pill/分段环只计 running，quiet 不入帧
    sess = [{"title": "a", "state": "running"}, {"title": "b", "state": "quiet"}]
    f = build_frame(HooksState(), None, seq=1, sessions=sess)
    assert f["qoder"]["active_sessions"] == [{"title": "a", "state": "running"}]

def test_cron_none_keeps_idle():
    f = build_frame(HooksState(), None, seq=1)
    assert f["qoder"]["state"] == "idle"
    assert f["cron"]["stale"] is True
def test_meta_passthrough():
    meta = {"owner": "Demo10", "serial": "DEMO-001", "fw_version": "0.1.0", "team": ["BSI"]}
    f = build_frame(HooksState(), None, seq=1, meta=meta)
    assert f["meta"]["serial"] == "DEMO-001"
    assert f["meta"]["owner"] == "Demo10"

def test_meta_default():
    f = build_frame(HooksState(), None, seq=1)
    assert f["meta"]["serial"] == "BSI-2027-000"

def test_meta_privacy():
    meta = dict(token="private",owner="team",extra="hidden")
    assert build_frame(HooksState(),None,1,meta=meta)["meta"] == {"owner":"team"}
