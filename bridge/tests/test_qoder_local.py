import qoder_local as q
from frame import HooksState
from watch_usb import frame
def test_local_events(tmp_path,monkeypatch):
    monkeypatch.setattr(q,"DB_PATH",tmp_path/"missing")
    h=HooksState()
    for state in ("idle","running","awaiting","error"):
        h.update(state)
        assert frame("qoder",q.sample(h),1)["qoder"]["state"]==state
