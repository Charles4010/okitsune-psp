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
    data = b[1052:]
    if fmt == 2:
        im = Image.frombytes('RGBA', (w, h), data[:w*h*4])
    else:
        pal = data[:1024]
        idx = data[1024:1024+w*h]
        im = Image.new('RGBA', (w, h))
        px = im.load()
        for i, v in enumerate(idx):
            px[i % w, i // w] = (pal[v*4], pal[v*4+1], pal[v*4+2], pal[v*4+3])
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
