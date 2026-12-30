import json
from manage_qoder_hooks import manage

def test_merge_and_remove(tmp_path):
    p=tmp_path/'.qoder/settings.json'
    p.parent.mkdir()
    saved={'hooks':{'QueryEnd':[{'existing':True}]},'unrelated':True}
    p.write_text(json.dumps(saved))
    original=p.read_bytes()
    manage(tmp_path,True)
    manage(tmp_path,True)
    assert len(json.loads(p.read_bytes())['hooks']['QueryEnd'])==2
    manage(tmp_path,False)
    assert p.read_bytes()==original
    manage(tmp_path,True)
    other=json.loads(p.read_bytes())
    other['later']=42
    p.write_text(json.dumps(other))
    manage(tmp_path,False)
    assert json.loads(p.read_bytes())==dict(saved,later=42)
