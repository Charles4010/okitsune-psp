#!/usr/bin/env python3
"""Convert the 30 hashed pieces of the map16 凭依峠 parallax (!TOUGE1) to T8.

The RGBA4444 pieces total 13.3 MB and made map16 hit the 20 MB PSP heap limit
right after loading the map atlases (FATAL: out of memory, atlas_m016_2).
T8 (fmt=0) halves the RAM to 6.6 MB.  Files are addressed by their FNV-1a
short names (_xxxxxxxx.tex); see psp/src/main.c asset_short_name().
"""
import os, shutil, struct
import sys
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import DATA, WORK

TEX = os.path.join(DATA, "tex")
BAK = os.path.join(WORK, "tex_touge_t8_orig_20261229")
MS0 = os.environ.get("OKITSUNE_MIRROR_TEX", "")

def fnv(s):
    h = 2166136261
    for b in s.encode():
        h ^= b; h = (h * 16777619) & 0xffffffff
    return "_%08x.tex" % h

def quantize_t8(img):
    px = img.load(); w, h = img.size
    q = img.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    pal = q.getpalette()
    qpx = q.load(); amap = {}
    for y in range(0, h, max(1, h // 64)):
        for x in range(0, w, max(1, w // 64)):
            i = qpx[x, y]; amap[i] = max(amap.get(i, 0), px[x, y][3])
    rgba = []
    for i in range(256):
        r, g, b = pal[i*3], pal[i*3+1], pal[i*3+2]; a = amap.get(i, 0)
        if a < 8: a = 0; r = g = b = 0
        rgba.append((r, g, b, a))
    return q, rgba

def main():
    os.makedirs(BAK, exist_ok=True)
    before = after = 0
    for i in range(30):
        logical = "parallaxes_!TOUGE1_%d.tex" % i
        name = fnv(logical)
        p = os.path.join(TEX, name)
        b = open(p, "rb").read()
        fmt = b[8]; w, h = struct.unpack_from("<HH", b, 22)
        if fmt == 0:
            print(i, name, "already T8"); continue
        assert fmt == 1 and len(b) == 1052 + w*h*2, (i, name, fmt, len(b), w, h)
        bk = os.path.join(BAK, name)
        if not os.path.exists(bk): open(bk, "wb").write(b)
        px = b[1052:]
        raw = bytearray(w*h*4)
        for k in range(w*h):
            v = px[k*2] | (px[k*2+1] << 8)
            raw[k*4]   = (v & 15) * 17
            raw[k*4+1] = ((v >> 4) & 15) * 17
            raw[k*4+2] = ((v >> 8) & 15) * 17
            raw[k*4+3] = ((v >> 12) & 15) * 17
        rgba = Image.frombytes("RGBA", (w, h), bytes(raw))
        q, pal = quantize_t8(rgba); data = q.tobytes()
        hdr = bytearray(b[:28]); hdr[8] = 0
        out = bytes(hdr) + b"".join(bytes(x) for x in pal) + data
        open(p, "wb").write(out)
        if MS0:
            ms = os.path.join(MS0, name)
            if os.path.exists(ms): open(ms, "wb").write(out)
        before += len(b); after += len(out)
        print(i, name, w, h, len(b), "->", len(out))
    print("total", before, "->", after, "saved", before - after)

if __name__ == "__main__":
    main()
