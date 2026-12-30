"""USB CDC 串口 NDJSON 推送，自动探测/重连。"""
import os
from serial.tools import list_ports
import json
import serial

def is_bridge_port(port):
    """Use the same CDC candidates for USB takeover and bridge discovery."""
    return port.vid == 0x303A and "ESP32-S3-DevKitC" in (port.description or "")

def encode_usb(frame):
    # Avoid full USB packets on the original TinyUSB build (128 bytes loses frame_id).
    data = json.dumps(frame, ensure_ascii=False, separators=(",", ":")).encode()
    return data + (b" " if (len(data)+1) % 64 == 0 else b"") + b"\n"

def find_port():
    target = os.getenv("WATCH_USB_SERIAL")
    ports = [p.device for p in list_ports.comports()
             if p.device.startswith("/dev/cu.usbmodem")
             and p.vid == 0x303A and (p.pid != 0x1001 or "ESP32-S3-DevKitC" in (getattr(p,"description","") or ""))
             and (target is None or p.serial_number == target)]
    return ports[0] if len(ports) == 1 else None

class SerialPusher:
    def __init__(self, port=None):
        self._fixed_port = self.port = port
        self._serial = None
        self._last_ok = 0.0

    def _open(self):
        return serial.Serial(self.port, 115200, timeout=0, write_timeout=1)

    def push(self, frame):
        import time as _t
        # watchdog：15s 无成功推帧→强制重建句柄（macOS CDC 死句柄 write 可阻塞主循环）
        if self._serial is not None and self._last_ok and _t.time() - self._last_ok > 15:
            try:
                self._serial.close()
            except Exception:
                pass
            self._serial = None
        if self._serial is None:
            port = self._fixed_port or find_port()
            if not port:
                return False
            try:
                self.port = port
                self._serial = self._open()
                self._last_week = None
            except Exception:
                self._serial = None
                return False
        try:
            week=frame.get("wx7")
            outgoing=frame
            if week and week==self._last_week:
                outgoing={k:v for k,v in frame.items() if k!="wx7"}
            wire=encode_usb(outgoing)
            if len(wire)>4096:
                raise ValueError("USB frame exceeds watch buffer")
            n=self._serial.write(wire)
            if n is not None and n!=len(wire):
                raise OSError("incomplete USB write")
            if week:
                self._last_week=week
            self._last_ok = _t.time()
            return True
        except Exception:
            try:
                self._serial.close()
            except Exception:
                pass
            self._serial = None
            return False