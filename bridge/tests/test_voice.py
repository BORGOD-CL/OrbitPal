import base64,pytest
from talk import Audio
def test_voice_audio():
    a=Audio();a.feed(b'PTT 4222')
    raw=bytes(range(256))*32+bytes(252)
    for i in range(0,len(raw),384):a.feed(b'@'+base64.b64encode(raw[i:i+384]))
    assert a.feed(b'PTT_END')==raw
def test_voice_invalid():
    for line in [b'PTT 320001',b'@AAA',b'PTT_END']:
        with pytest.raises(ValueError):Audio().feed(line)
