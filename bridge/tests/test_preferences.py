import pytest
from preferences import COMMAND,location
from weather7 import Weather

def test_allowed():
    assert all(COMMAND.fullmatch(x) for x in ('usb=0','theme=7','theme=8','off=600','release=1','bright=100','place=Chengdu,3067,10407'))
    assert not any(COMMAND.fullmatch(x) for x in ('gift=H','theme=9','off=42','bright=0','lang=2','eco=1\nusb=1'))

def test_custom(tmp_path,monkeypatch):
    p=tmp_path/'weather.json'
    p.write_text('{"enabled":false}')
    monkeypatch.setattr("weather7.__file__",str(tmp_path/"weather7.py"))
    w=Weather()
    c=location('Chengdu,3067,10407')
    assert c['latitude']==30.67 and w.select(3,c) and not w.select(3,c)
    assert w.select(2) and not w.refresh()
    assert not location('X,9999,10407') and not location('X,3020,0')

def test_no_replay(monkeypatch):
    import os
    from preferences import Controls
    old=Controls()
    link=Controls()
    r,w=os.pipe()
    with os.fdopen(r,'rb') as reader,os.fdopen(w,'wb',buffering=0) as writer:
        monkeypatch.setattr("sys.stdin",reader)
        writer.write((old.session+' lang=1\n'+link.session+' gift=1\n').encode())
        assert link.poll() is None
        link.active=True
        assert link.poll() is None
        writer.write((link.session+' theme=7\n').encode())
        assert link.poll()=='theme=7','theme=8'
        writer.write((link.session+' permission\n'+link.session+' bright=71\n').encode())
        assert link.poll()=='permission'
        assert link.poll()=='bright=71'

def test_rc5_actions():
    assert COMMAND.fullmatch("permission")
    assert all(COMMAND.fullmatch(f"preview={n}") for n in range(4))
    assert not COMMAND.fullmatch("preview=4")
    assert not COMMAND.fullmatch("preview=1;gift=H")
