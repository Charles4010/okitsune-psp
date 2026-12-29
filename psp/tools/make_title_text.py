#!/usr/bin/env python
"""Pre-render title-screen texts with the game's own TTF (font_cn.ttf)
into OKTX T8 texture files used by the PSP engine.

Outputs (in psp/data/tex/):
  tt_start1.tex  "开始游戏"   (14px, light fill + dark outline)
  tt_start2.tex  "继续游戏"
  tt_start3.tex  "设置"
  tt_press.tex   "Press START Button" (18px, START in gold)
"""
import os
import struct
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONT = os.path.join(ROOT, 'www', 'fonts', 'font_cn.ttf')
OUT = os.path.join(ROOT, 'psp', 'data', 'tex')

FILL = (235, 235, 235)
GOLD = (255, 205, 60)
STROKE = (60, 50, 40)
BASES = [FILL, GOLD, STROKE]


def pow2_up(v):
    p = 1
    while p < v:
        p <<= 1
    return p


def encode_t8(img):
    """RGBA -> (palette 256x4, indices bytes). Palette: 0 transparent,
    then 3 bases x 15 alpha buckets."""
    img = img.convert('RGBA')
    w, h = img.size
    px = img.load()
    pal = [(0, 0, 0, 0)] * 256
    for bi, (r, g, b) in enumerate(BASES):
        for k in range(1, 16):
            a = min(255, k * 17)
            pal[1 + bi * 15 + (k - 1)] = (r, g, b, a)
    out = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a < 8:
                out[y * w + x] = 0
                continue
            best = 0
            bd = 1 << 30
            for bi, (br, bg, bb) in enumerate(BASES):
                dr = r - br; dg = g - bg; db = b - bb
                d = dr * dr + dg * dg + db * db
                if d < bd:
                    bd = d; best = bi
            k = int(round(a / 17.0))
            if k < 1: k = 1
            if k > 15: k = 15
            out[y * w + x] = 1 + best * 15 + (k - 1)
    pal_bytes = bytearray()
    for (r, g, b, a) in pal:
        pal_bytes += bytes((r, g, b, a))
    return bytes(pal_bytes), bytes(out)


def write_tex(name, img):
    """Write img (RGBA) as OKTX RGBA8888 texture padded to pow2."""
    img = img.convert('RGBA')
    w, h = img.size
    W, H = pow2_up(w), pow2_up(h)
    canvas = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    canvas.paste(img, (0, 0))
    path = os.path.join(OUT, name + '.tex')
    with open(path, 'wb') as f:
        f.write(b'OKTX')
        f.write(struct.pack('<I', 1))
        f.write(bytes([2, 0]))
        f.write(struct.pack('<HHHH', 0, 0, 0, 0))
        f.write(struct.pack('<HH', 256, 256))
        f.write(struct.pack('<HHH', W, H, 0))
        f.write(b'\0' * 1024)
        f.write(canvas.tobytes())
    print('%s.tex  content %dx%d  canvas %dx%d (RGBA8888)' % (name, w, h, W, H))
    return w, h


def render_plain(text, size, stroke_w=1):
    f = ImageFont.truetype(FONT, size)
    tmp = Image.new('RGBA', (400, 80), (0, 0, 0, 0))
    d = ImageDraw.Draw(tmp)
    d.text((4, 4), text, font=f, fill=FILL, stroke_width=stroke_w, stroke_fill=STROKE)
    bb = tmp.getbbox()
    return tmp.crop((bb[0] - 1, bb[1] - 1, bb[2] + 1, bb[3] + 1))


def render_press(size=18, stroke_w=2):
    f = ImageFont.truetype(FONT, size)
    tmp = Image.new('RGBA', (500, 80), (0, 0, 0, 0))
    d = ImageDraw.Draw(tmp)
    parts = [('Press ', FILL), ('START', GOLD), (' Button', FILL)]
    x = 4
    for s, col in parts:
        d.text((x, 4), s, font=f, fill=col, stroke_width=stroke_w, stroke_fill=STROKE)
        x += f.getlength(s)
    bb = tmp.getbbox()
    return tmp.crop((bb[0] - 1, bb[1] - 1, bb[2] + 1, bb[3] + 1))


def main():
    os.makedirs(OUT, exist_ok=True)
    for i, s in enumerate(['开始游戏', '继续游戏', '设置']):
        img = render_plain(s, 16, 1)
        write_tex('tt_start%d' % (i + 1), img)
    img = render_press(18, 2)
    write_tex('tt_press', img)


if __name__ == '__main__':
    main()
