from frag import encode, decode

def test_roundtrip():
    payload = b'{"frame_id": 7, "qoder": {"state": "running"}}\n'
    chunks = encode(7, payload, mtu_payload=16)
    assert len(chunks) > 1
    fid, out = decode(chunks)
    assert fid == 7 and out == payload

def test_out_of_order():
    payload = b"x" * 100
    chunks = encode(3, payload, mtu_payload=32)
    fid, out = decode(list(reversed(chunks)))
    assert fid == 3 and out == payload

def test_missing_chunk():
    chunks = encode(3, b"y" * 100, mtu_payload=32)
    assert decode(chunks[:-1]) is None

def test_empty():
    assert decode([]) is None
