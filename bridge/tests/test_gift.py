import pytest
import gift
import weather7


def test_gift_validation():
    a={'city':'Beijing','lines':['春风得意','万事如意']}
    assert gift.validate([a])==['B春风得意万事如意']
    assert gift.packet('Hangzhou',['',''])=='H'
    with pytest.raises(ValueError):gift.validate([a,a])
    for lines in [['春风','万事如意'],['春风得意',''],['1234','5678']]:
        with pytest.raises(ValueError):gift.packet('Beijing',lines)


def test_override_invalidates_old_weather(monkeypatch,tmp_path):
    monkeypatch.setattr(weather7,'__file__',str(tmp_path/'weather7.py'))
    monkeypatch.setattr(weather7.threading.Thread,'start',lambda self:None)
    w=weather7.Weather()
    w.payload='Hangzhou,old'
    assert w.select(2) and w.cfg['city']=='Beijing'
    msg={}
    w.attach(msg)
    assert msg=={}
    w.payload='Beijing,new'
    assert not w.select(2)
    w.attach(msg)
    assert msg['wx7']=='Beijing,new'
    assert w.select(1) and w.cfg['city']=='Hangzhou'
    assert w.select(0) and w.cfg is w.default
