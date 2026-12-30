# -*- coding: utf-8 -*-
"""Convert .tex textures back to PNG for inspection.

Usage:
    python tex2png.py [-o OUT_DIR] file.tex [file.tex ...]
Output: <OUT_DIR or same directory as input>/<name>.png
The output directory can also be set with OKITSUNE_PNG_OUT.
"""
import os, struct, sys
from PIL import Image

def load_tex(path):
    b = open(path, 'rb').read()
    assert b[:4] == b'OKTX', path[:20]
    fmt = b[8]
    w, h = struct.unpack_from('<HH', b, 22)
    # Header is 28 bytes; for fmt==0 the 1024-byte RGBA palette sits directly
    # after it and pixels start at 1052.  fmt==1 (RGBA4444) and fmt==2
    # (RGBA8888) also start their pixels at 1052 (the palette area is unused).
    pal = b[28:1052]
    data = b[1052:]
    if fmt == 2:
        im = Image.frombytes('RGBA', (w, h), data[:w*h*4])
    elif fmt == 1:
        px = data[:w*h*2]
        rgba = bytearray(w*h*4)
        for i in range(w*h):
            v = px[i*2] | (px[i*2+1] << 8)
            rgba[i*4] = (v & 15) * 17
            rgba[i*4+1] = ((v >> 4) & 15) * 17
            rgba[i*4+2] = ((v >> 8) & 15) * 17
            rgba[i*4+3] = ((v >> 12) & 15) * 17
        im = Image.frombytes('RGBA', (w, h), bytes(rgba))
    else:
        idx = data[:w*h]
        im = Image.frombytes('P', (w, h), idx)
        im.putpalette(b''.join(bytes((pal[i*4], pal[i*4+1], pal[i*4+2])) for i in range(256)))
        alpha = bytes(pal[i*4+3] for i in range(256))
        im.putalpha(Image.frombytes('L', (w, h), idx).point(alpha))
        im = im.convert('RGBA')
    return im

def main(argv):
    args = list(argv)
    out_dir = os.environ.get('OKITSUNE_PNG_OUT', '')
    if args[:1] in (['-o'], ['--out']):
        if len(args) < 3:
            raise SystemExit('usage: tex2png.py [-o OUT_DIR] file.tex [...]')
        out_dir = args[1]
        args = args[2:]
    if not args:
        raise SystemExit('usage: tex2png.py [-o OUT_DIR] file.tex [...]')
    for name in args:
        im = load_tex(name)
        base = os.path.splitext(os.path.basename(name.replace('\\', '/')))[0]
        target_dir = out_dir or os.path.dirname(os.path.abspath(name))
        os.makedirs(target_dir, exist_ok=True)
        out = os.path.join(target_dir, base + '.png')
        im.save(out)
        print(out, im.size)

if __name__ == '__main__':
    main(sys.argv[1:])
