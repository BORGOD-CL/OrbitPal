"""Verify bundled Qdaya themes and stage them without replacing user data."""
import hashlib
from pathlib import Path

root = Path(__file__).resolve().parents[1]
expected = (root/'themes/SHA256SUMS').read_text().split()[0]
data = (root/'themes/qdaya.rgb565').read_bytes()
if len(data) != 15122688 or hashlib.sha256(data).hexdigest() != expected:
    raise SystemExit('Theme integrity check failed')
target = root/'data/assets/packed/assets.bin'
target.parent.mkdir(parents=True, exist_ok=True)
(root/'data/screenshots').mkdir(parents=True, exist_ok=True)
if target.exists():
    if target.read_bytes() != data:
        raise SystemExit('Different assets.bin already exists. Back it up and move it first.')
else:
    with target.open('xb') as f:
        f.write(data)
print('Qdaya + 7 Agent themes verified', expected)
