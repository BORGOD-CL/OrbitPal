import json
from serial_push import SerialPusher

class FakeSerial:
    def __init__(self, **kw):
        self.written = []
        self.is_open = True
    def write(self, b): self.written.append(b)
    def close(self): self.is_open = False

def test_push_writes_ndjson(monkeypatch):
    p = SerialPusher(port="FAKE")
    monkeypatch.setattr(p, "_open", lambda: FakeSerial())
    p.push({"frame_id": 1, "qoder": {"state": "running"}})
    s = p._serial
    assert len(s.written) == 1
    assert s.written[0].endswith(b"\n")
    assert json.loads(s.written[0])["qoder"]["state"] == "running"

def test_push_swallows_serial_error(monkeypatch):
    class Broken(FakeSerial):
        def write(self, b): raise OSError("device gone")
    p = SerialPusher(port="FAKE")
    monkeypatch.setattr(p, "_open", lambda: Broken())
    p.push({"frame_id": 1})   # 不应抛异常
    assert p._serial is None  # 已置空待重连
def test_usb_filter(monkeypatch):
    from types import SimpleNamespace
    import serial_push as sp
    monkeypatch.delenv("WATCH_USB_SERIAL", raising=False)
    def port(pid, sn):
        return SimpleNamespace(device="/dev/cu.usbmodem"+sn,vid=0x303a,pid=pid,serial_number=sn)
    ports=[port(0x1001,"rom")]
    monkeypatch.setattr(sp.list_ports,"comports",lambda:ports)
    assert sp.find_port() is None
    ports.append(port(2,"A"))
    assert sp.find_port().endswith("A")
    ports.append(port(2,"B"))
    assert sp.find_port() is None
    monkeypatch.setenv("WATCH_USB_SERIAL","B")
    assert sp.find_port().endswith("B")

def test_usb_boundaries():
    from serial_push import encode_usb
    for n in range(300):
        f = {"state":"error","label":"鸭"*n}
        b = encode_usb(f)
        assert b.endswith(b"\n") and len(b)%64 and json.loads(b)==f

def test_week_once_and_reconnect(monkeypatch):
    p=SerialPusher("FAKE")
    monkeypatch.setattr(p,"_open",lambda:FakeSerial())
    f=dict(frame_id=1,wx7="week")
    assert p.push(f) and p.push(f)
    assert "wx7" in json.loads(p._serial.written[0])
    assert "wx7" not in json.loads(p._serial.written[1])
    assert f["wx7"]=="week"
    p._serial=None
    assert p.push(f) and "wx7" in json.loads(p._serial.written[0])
    assert p.push(dict(wx7="new")) and "wx7" in json.loads(p._serial.written[1])

def test_application_and_rom_share_pid(monkeypatch):
    from types import SimpleNamespace
    import serial_push as sp
    monkeypatch.delenv("WATCH_USB_SERIAL",raising=False)
    p=SimpleNamespace(device="/dev/cu.usbmodemTEST",vid=0x303a,pid=0x1001,description="USB JTAG/serial debug unit")
    monkeypatch.setattr(sp.list_ports,"comports",lambda:[p])
    assert sp.find_port() is None
    p.description="Espressif ESP32-S3-DevKitC-1-N8 (8 MB QD, No PSRAM)"
    assert sp.find_port()==p.device
