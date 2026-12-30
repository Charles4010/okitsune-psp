#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Convert 4444/8888 parallax textures to T8 (256-colour RGBA palette).

Why: the real-PSP r7 boot.log (2026-12-30) showed the 1.2 MB texture VRAM arena
overflowing on maps 2/3/5; 512x512 RGBA4444 parallax pieces fell back to main
RAM, and GE sampling them from main RAM cost 42-47 ms/frame (16-19 fps).  Map3
then ran out of heap while loading atlas_m003_0.  T8 halves the footprint of
these full-screen background layers (512x512: 512 KB -> 256 KB; 512x256:
256 KB -> 128 KB), so with the reclaimed depth-buffer VRAM (1.5 MB total) all
of map5/map2/map3's layers fit in VRAM.

RGBA is quantised with Pillow FASTOCTREE (which separates colours by alpha);
the palette alpha is the mean alpha of all pixels mapped to each entry (the old
64x64 sampling heuristic in convert_tex.quantize_t8 was too coarse for these
light/cloud gradients).

Usage: python tools/convert_parallax_t8.py [--check]
"""
import glob
import os
import shutil
import struct
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import DATA, WORK
from sanitize_asset_names import phys_rel

TEXDIR = os.path.join(DATA, 'tex')
BACKUP = os.path.join(WORK, 'tex_parallax_t8_orig_20261230')
IMGIDX = os.path.join(DATA, 'imgidx.bin')


def decode(b):
    fmt = b[8]
    w, h = struct.unpack_from('<HH', b, 22)
    px = b[1052:]
    if fmt == 2:
        return Image.frombytes('RGBA', (w, h), px[:w * h * 4])
    if fmt == 1:
        out = bytearray(w * h * 4)
        for i in range(w * h):
            v = px[i * 2] | (px[i * 2 + 1] << 8)
            out[i * 4] = (v & 15) * 17
            out[i * 4 + 1] = ((v >> 4) & 15) * 17
            out[i * 4 + 2] = ((v >> 8) & 15) * 17
            out[i * 4 + 3] = ((v >> 12) & 15) * 17
        return Image.frombytes('RGBA', (w, h), bytes(out))
    raise ValueError('unexpected fmt %d' % fmt)


def quantize_rgba(img):
    """RGBA -> (P image, 256 RGBA palette entries) with all-pixel alpha."""
    img = img.convert('RGBA')
    q = img.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    rgb = q.getpalette() or []
    rgb = (rgb + [0] * (768 - len(rgb)))[:768]
    qpix = q.tobytes()
    apix = img.getchannel('A').tobytes()
    asum = [0] * 256
    acnt = [0] * 256
    for i, a in enumerate(apix):
        idx = qpix[i]
        asum[idx] += a
        acnt[idx] += 1
    pal = []
    for i in range(256):
        r, g, b = rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]
        a = (asum[i] + acnt[i] // 2) // acnt[i] if acnt[i] else 0
        if a < 8:
            r = g = b = a = 0
        pal.append((r, g, b, a))
    return q, pal


def main():
    check = '--check' in sys.argv
    # Parallax pieces whose logical names contain '!' etc. are stored under
    # UMD-safe hashed physical names (e.g. _xxxxxxxx.tex).  imgidx keeps the
    # logical names, so resolve each piece through the same phys_rel() mapping
    # the engine's data_path_safe() implements.
    files = set(glob.glob(os.path.join(TEXDIR, 'parallaxes_*.tex')))
    if os.path.exists(IMGIDX):
        b = open(IMGIDX, 'rb').read()
        count = struct.unpack_from('<I', b, 5)[0]
        p = 9
        for _ in range(count):
            nl = struct.unpack_from('<H', b, p)[0]; p += 2
            name = b[p:p + nl].decode('utf-8'); p += nl
            _cw, _ch, _mw, _mh, npieces = struct.unpack_from('<HHHHH', b, p); p += 10
            for _j in range(npieces):
                fl = struct.unpack_from('<H', b, p)[0]; p += 2
                fn = b[p:p + fl].decode('utf-8'); p += fl
                p += 4  # c0, r0
                if name.startswith('parallaxes/'):
                    files.add(os.path.join(TEXDIR, phys_rel(fn)))
    files = sorted(files)
    n = 0
    before = after = 0
    for p in files:
        name = os.path.basename(p)
        if not os.path.exists(p):
            print('SKIP missing', name)
            continue
        b = open(p, 'rb').read()
        if len(b) < 1052 or b[:4] != b'OKTX':
            print('SKIP bad', name)
            continue
        fmt = b[8]
        if fmt == 0:
            continue
        img = decode(b)
        q, pal = quantize_rgba(img)
        data = q.tobytes()
        hdr = bytearray(b[:28])
        hdr[8] = 0
        out = bytes(hdr) + b''.join(bytes(x) for x in pal) + data
        assert len(out) == 28 + 1024 + img.size[0] * img.size[1], (name, len(out))
        n += 1
        before += len(b)
        after += len(out)
        if not check:
            os.makedirs(BACKUP, exist_ok=True)
            bk = os.path.join(BACKUP, name)
            if not os.path.exists(bk):
                shutil.copy2(p, bk)
            tmp = p + '.tmp_t8'
            open(tmp, 'wb').write(out)
            os.replace(tmp, p)
        print('%-34s fmt%d %dx%d  %7d -> %7d' % (name, fmt, img.size[0], img.size[1], len(b), len(out)))
    print('converted %d parallax textures, %d -> %d bytes (saved %d)' % (n, before, after, before - after))
    if check:
        print('dry run only; pass without --check to rewrite (original saved to %s)' % BACKUP)


if __name__ == '__main__':
    main()
