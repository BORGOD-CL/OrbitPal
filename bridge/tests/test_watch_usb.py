from watch_usb import frame
import pytest,json

@pytest.mark.parametrize('platform',["codex","qoder"])
def test_adapter(platform):
    f=frame(platform,dict(state="running",active=2,done=3,failed=1,title="hidden",token="hidden"),42)
    assert len(f[platform]["active_sessions"])==2 and f[platform]["today_done"]==3
    assert f["cron"]["today"]["fail"]==1 and f["frame_id"]==42
    assert "hidden" not in json.dumps(f)
    assert ("qoder" if platform=="codex" else "codex") not in f

@pytest.mark.parametrize('entry',[dict(active=9),dict(active=-1),dict(done=True),dict(failed=256),dict(state="junk")])
def test_invalid(entry):
    with pytest.raises(ValueError):
        frame("codex",{"state":"idle",**entry},1)
