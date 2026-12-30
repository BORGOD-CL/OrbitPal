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

@pytest.mark.parametrize("samples", [4000, 64000, 320000])
def test_ble_receive_splits(samples):
    # Device sends 90 PCM16 samples per line. Pipe reads can split anywhere.
    source = bytes((i * 17) % 256 for i in range(samples * 2))
    stream = bytearray(b'PTT %d\n' % samples)
    for pos in range(0, len(source), 180):
        packet = b'@' + base64.b64encode(source[pos:pos + 180]) + b'\n'
        assert len(packet) <= 244
        stream.extend(packet)
    stream.extend(b'PTT_END\n')
    buf = b''
    audio = Audio()
    result = []
    for offset in range(0, len(stream), 173):
        buf += stream[offset:offset + 173]
        while b'\n' in buf:
            line, buf = buf.split(b'\n', 1)
            pcm = audio.feed(line)
            if pcm is not None:
                result.append(pcm)
    assert not buf and result == [source]


@pytest.mark.parametrize("description,vid,takeover", [
    ("USB JTAG/serial debug unit", 0x303A, False),
    (None, 0x303A, False),
    ("ESP32-S3-DevKitC", 0x1234, False),
    ("Espressif ESP32-S3-DevKitC-1-N8", 0x303A, True),
])
def test_usb_priority(monkeypatch, description, vid, takeover):
    from types import SimpleNamespace
    import radio_link
    ports = [SimpleNamespace(vid=0x303A, description="USB JTAG/serial debug unit"),
             SimpleNamespace(vid=vid, description=description)]
    monkeypatch.setattr(radio_link, "comports", lambda: ports)
    radio = SimpleNamespace(next=0)
    if takeover:
        with pytest.raises(OSError, match="USB takes priority"):
            Radio.usb(radio)
    else:
        Radio.usb(radio)
