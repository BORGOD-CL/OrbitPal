"""BLE central（bleak）：扫描 QoderWatch-* → 连接 → 订阅 TX → 分片写 RX；断线重扫。"""
import asyncio
import json
import threading
from frag import encode

SVC = "7b1f0001-8c2d-4e6a-9f3b-2a5c8d0e1f01"
RX = "7b1f0002-8c2d-4e6a-9f3b-2a5c8d0e1f01"
TX = "7b1f0003-8c2d-4e6a-9f3b-2a5c8d0e1f01"

class BleCentral:
    def __init__(self, holder, interval=5.0):
        self.holder = holder
        self.interval = interval
        self.last_push = None
        self.connected = False
    def start(self):
        threading.Thread(target=self._run, daemon=True).start()
    def _run(self):
        asyncio.run(self._loop())
    async def _loop(self):
        from bleak import BleakScanner, BleakClient
        while True:
            dev = await BleakScanner.find_device_by_filter(
                lambda d, ad: (d.name or "").startswith("QoderWatch-"), timeout=10)
            if not dev:
                await asyncio.sleep(2); continue
            try:
                async with BleakClient(dev) as client:
                    self.connected = True
                    await client.start_notify(TX, lambda c, d: None)
                    mtu = client.mtu_size - 3
                    while client.is_connected:
                        frame, _ = self.holder.get()
                        if frame is not None and frame is not self.last_push:
                            payload = (json.dumps(frame, ensure_ascii=False) + "\n").encode()
                            for chunk in encode(frame.get("frame_id", 0), payload, mtu - 4):
                                await client.write_gatt_char(RX, chunk, response=False)
                            self.last_push = frame
                        await asyncio.sleep(self.interval)
            except Exception as e:
                print("ble link lost:", e)
            self.connected = False
            await asyncio.sleep(2)
