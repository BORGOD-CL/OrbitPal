"""Build an original RGB565 test pattern pack. Never overwrite a real pack."""
from pathlib import Path
import re
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
manifest = (ROOT/'firmware/src/assets_manifest.h').read_text()
entries = re.findall(r'\{"[^"]+", (\d+), (\d+), (\d+), (\d+), (\d+)\}', manifest)
if not entries or len(entries) != int(re.search(r'PACK_COUNT = (\d+)', manifest)[1]):
    raise ValueError('Unsupported manifest')
out = ROOT/'data/assets/packed/assets.bin'
out.parent.mkdir(parents=True, exist_ok=True)
(ROOT/'data/screenshots').mkdir(parents=True, exist_ok=True)
palette = [0xFE26, 0x4DFF, 0xF391, 0x66B4, 0xB47F, 0xFC45, 0x8E9F, 0xDEFB]
pack = bytearray()
avatar = 0
for i, row in enumerate(entries):
    kind, offset, frames, w, h = map(int, row)
    if offset != len(pack) or offset+frames*w*h*2 > 20*1024**2:
        raise ValueError(f'Invalid layout at {i}')
    color = palette[(avatar//2 if kind else i) % len(palette)]
    avatar += kind
    y, x = np.ogrid[-1:1:h*1j, -1:1:w*1j]
    for k in range(frames):
        v = y + .08*np.sin(2*np.pi*k/frames)
        pixels = np.zeros((h,w), dtype='<u2')
        pixels[x*x+v*v < .81] = color
        pixels[(x/.76)**4+(v/.44)**4 < 1] = 0x1084
        pixels[((abs(x)-.31)/.085)**2+(v/(.035 if k==4 else .16))**2 < 1] = 0xFFFF
        pack.extend(pixels.tobytes())
with out.open('xb') as stream:
    stream.write(pack)
print(len(entries), 'entries,', len(pack), 'bytes')
