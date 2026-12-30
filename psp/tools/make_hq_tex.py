import struct
import os
import sys
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import PSP, DATA, WORK

OUT = os.path.join(DATA, 'tex')
MIRROR = os.environ.get('OKITSUNE_MIRROR_TEX', '')   # optional memstick data/tex

def hq(src, name):
    im = Image.open(src).convert('RGBA')
    im = im.resize((512, 512), Image.LANCZOS)
    data = im.tobytes()           # RGBA8888 (PSP little-endian order R,G,B,A)
    out = bytearray()
    out += b'OKTX'
    out += struct.pack('<I', 1)
    out += bytes([2, 0])          # fmt=2 RGBA8888, flags=0
    out += struct.pack('<HHHH', 0, 0, 0, 0)
    out += struct.pack('<HH', 128, 113)
    out += struct.pack('<HHH', 512, 512, 0)
    out += b'\0' * 1024
    out += data
    for d in ([OUT] + ([MIRROR] if MIRROR else [])):
        p = os.path.join(d, name)
        with open(p, 'wb') as f:
            f.write(out)
        print('wrote', p, len(out))

hq(os.path.join(WORK, 'img', 'titles1', 'MainetitleC.png'), 'titles1_MainetitleC.tex')
hq(os.path.join(PSP, 'screenshots', 'orig_splash_madewithmv2.png'), 'system_MadeWithMv2.tex')
