import base64,json
import pytest
from radio_link import compact, Radio
from watch_usb import frame
from serial_push import encode_usb
from preferences import COMMAND
from talk import Audio

@pytest.mark.parametrize("profile",["codex","qoder"])
def test_wireless(profile):
    obj=frame(profile,dict(state="awaiting",active=2,done=3),23)
    obj.update(pref='pair=11223344',tasks='private',wx7='private',gift='private',test_view='private',ptt='ready')
    msg=compact(encode_usb(obj))
    assert b'private' not in msg and b'pair=' not in msg
    assert json.loads(msg)[profile]['state']=='awaiting' and json.loads(msg)['ptt']=='ready'

def test_pair():
    assert COMMAND.fullmatch('pair=01234abc') and COMMAND.fullmatch('pair=off')
    assert not COMMAND.fullmatch('pair=01234ABC') and not COMMAND.fullmatch('pair=abc')
    with pytest.raises(ValueError): Radio('/dev/null','other')

def test_segmented_audio():
    pcm=bytes(range(256))*2500
    audio=Audio()
    lines=[b'PTT 320000']+[b'@'+base64.b64encode(pcm[i:i+384]) for i in range(0,len(pcm),384)]
    for line in lines[:-1]:audio.feed(line)
    with pytest.raises(ValueError):audio.feed(b'PTT_END')
    audio.feed(lines[-1])
    assert audio.feed(b'PTT_END')==pcm
