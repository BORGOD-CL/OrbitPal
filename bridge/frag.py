"""BLE 分片协议（spec §4.4）：头 [frame_id u16][idx u8][total u8] + payload。"""
import struct

def encode(frame_id: int, payload: bytes, mtu_payload: int = 244):
    total = (len(payload) + mtu_payload - 1) // mtu_payload or 1
    out = []
    for i in range(total):
        chunk = payload[i * mtu_payload:(i + 1) * mtu_payload]
        out.append(struct.pack("<HBB", frame_id & 0xFFFF, i, total) + chunk)
    return out

def decode(chunks):
    """chunks: list[bytes] 乱序可；返回 (frame_id, payload) 或 None。"""
    if not chunks:
        return None
    fid = total = None
    parts = {}
    for c in chunks:
        if len(c) < 4:
            return None
        f, i, t = struct.unpack("<HBB", c[:4])
        if fid is None:
            fid, total = f, t
        if f != fid or t != total or i >= total:
            return None
        parts[i] = c[4:]
    if total is None or len(parts) != total:
        return None
    return fid, b"".join(parts[i] for i in range(total))
