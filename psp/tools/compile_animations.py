# -*- coding: utf-8 -*-
"""Compile RPG Maker MV Animations.json into the PSP animation table.

Output: psp/data/anim.bin  ("OKAN" v1, little endian)

The runtime (src/anim.c) plays map "Show Animation" (event code 212) exactly
like MV's Sprite_Animation: the animation's frames advance at MV's fixed rate
of 4 game ticks per frame, cells are drawn in frame order with MV's
pattern/x/y/scale/rotation/mirror/opacity/blend semantics, and screen-flash
timings (flashScope 2) are reproduced.  The JSON is 455 KB; the compact table
is ~90 KB and is decoded on demand by anim.c.

Layout
------
header (12 bytes):
    char  magic[4] = "OKAN"
    u16   version  = 1
    u16   animation count
    u32   total file size (for a quick sanity check in the runtime)
record, repeated in ascending id order:
    u16 id
    u8  position            (0=head, 1=center, 2=feet, 3=screen)
    u8  flags               (reserved, 0)
    u16 nframes
    u16 ntims
    u16 hue1, hue2          (MV animation1Hue / animation2Hue; stored for
                             reference, the PSP runtime does not hue-shift)
    u16 len(name), u16 len(sheet1), u16 len(sheet2)
    u8  name[len], sheet1[len], sheet2[len]        (UTF-8, no terminator)
    timing[ntims]           (9 bytes each; MV timings[] entries)
        u16 frame, u16 flashDuration, u8 flashScope, u8 r, u8 g, u8 b, u8 a
    frame[nframes]
        u8 ncells           (only drawable cells, at most 16 = MV's cell
                             sprite pool; pattern < 0 cells are omitted)
        cell[ncells]        (11 bytes each)
            u8  pattern     (0..99 -> sheet1 cell, 100..199 -> sheet2 cell)
            i16 x, i16 y    (MV 1024x576 pixels, relative to the target)
            u16 scale       (percent, 100 = 1.0)
            i16 rotation    (degrees, MV clockwise)
            u8  opacity     (0..255)
            u8  flags       (bit0 = mirror, bits1..2 = blend 0/1/2)

Cells that reference an empty sheet, a sheet missing from imgidx.bin, or a
pattern outside the sheet's 5-column x floor(mv_h/192)-row grid are dropped
(matching MV: those sample nothing useful).  The SE entries attached to
timings are not compiled: the PSP port does not load the MV SE database for
map animations.

Run:  python tools/compile_animations.py
      python tools/compile_animations.py --check   (validate only, don't write)
"""
import json
import os
import struct
import sys
import hashlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import WWW, DATA

OUT = os.path.join(DATA, 'anim.bin')
IDX = os.path.join(DATA, 'imgidx.bin')
MAGIC = b'OKAN'
VERSION = 1
RATE = 4                 # MV Sprite_Animation.setupRate()
MAX_CELLS = 16           # MV createCellSprites() pool size

# MV grid: animation sheets are 5 columns wide, 192x192 cells.
CELL_MV = 192


def load_animations():
    path = os.path.join(WWW, 'data', 'Animations.json')
    with open(path, 'r', encoding='utf-8') as f:
        raw = json.load(f)
    anims = [a for a in raw if a]
    anims.sort(key=lambda a: a['id'])
    return anims


def load_imgidx():
    """Parse imgidx.bin -> {logical: {'mv_w','mv_h','npieces'}}."""
    if not os.path.exists(IDX):
        return {}
    b = open(IDX, 'rb').read()
    if b[:5] != b'OKIDX':
        return {}
    p = 5
    count = struct.unpack_from('<I', b, p)[0]
    p += 4
    out = {}
    for _ in range(count):
        nl = struct.unpack_from('<H', b, p)[0]
        p += 2
        name = b[p:p + nl].decode('utf-8')
        p += nl
        cellw, cellh, mv_w, mv_h, npieces = struct.unpack_from('<HHHHH', b, p)
        p += 10
        for _j in range(npieces):
            fl = struct.unpack_from('<H', b, p)[0]
            p += 2 + fl + 4
        out[name] = {'mv_w': mv_w, 'mv_h': mv_h, 'npieces': npieces}
    return out


def cell_is_valid(pat, a1, a2, idx):
    """Mirror of MV's Sprite_Animation.updateCellSprite + the loaded bitmap.

    MV: sx = (pattern % 5) * 192; sy = floor((pattern % 100) / 5) * 192;
        bitmap = pattern < 100 ? bitmap1 : bitmap2.
    An empty name loads MV's empty bitmap, so nothing is visible; patterns
    past the bitmap's height/width also sample outside the sheet.
    """
    sheet = a1 if pat < 100 else a2
    if not sheet:
        return False
    ix = pat if pat < 100 else pat - 100
    if ix < 0 or ix > 99:
        return False
    col = ix % 5
    row = ix // 5
    ent = idx.get('animations/' + sheet)
    if not ent:
        return False
    cols = ent['mv_w'] // CELL_MV
    rows = ent['mv_h'] // CELL_MV
    return col < cols and row < rows


def pack_record(a, idx, stats):
    out = bytearray()

    def u8(v):
        nonlocal out
        out.append(v & 0xff)

    def u16(v):
        nonlocal out
        out += struct.pack('<H', v & 0xffff)

    def i16(v):
        nonlocal out
        out += struct.pack('<h', max(-32768, min(32767, v)))

    def string(s):
        nonlocal out
        e = (s or '').encode('utf-8')
        if len(e) > 0xffff:
            raise ValueError('string too long')
        u16(len(e))
        out += e

    name = a.get('name') or ''
    a1 = a.get('animation1Name') or ''
    a2 = a.get('animation2Name') or ''
    pos = int(a.get('position', 0))
    if pos < 0 or pos > 3:
        pos = 0
    frames = a.get('frames') or []
    timings = a.get('timings') or []

    u16(a['id'])
    u8(pos)
    u8(0)                      # flags
    u16(len(frames))
    u16(len(timings))
    u16(int(a.get('animation1Hue', 0)) & 0xffff)
    u16(int(a.get('animation2Hue', 0)) & 0xffff)
    # Documented layout: the three string lengths come first, then their
    # UTF-8 bytes.  (Previously each string was written length+data inline,
    # which made src/anim.c read the second/third lengths from inside the
    # first string and reject the whole table as empty.)
    e_name = (name or '').encode('utf-8')
    e_a1 = (a1 or '').encode('utf-8')
    e_a2 = (a2 or '').encode('utf-8')
    for _e in (e_name, e_a1, e_a2):
        if len(_e) > 0xffff:
            raise ValueError('string too long')
        u16(len(_e))
    out += e_name
    out += e_a1
    out += e_a2

    for t in timings:
        col = t.get('flashColor') or [0, 0, 0, 0]
        col = (list(col) + [0, 0, 0, 0])[:4]
        u16(int(t.get('frame', 0)))
        u16(max(0, int(t.get('flashDuration', 0))))
        u8(int(t.get('flashScope', 0)))
        for v in col:
            u8(max(0, min(255, int(v))))
        if t.get('se'):
            stats['se_timings'] += 1

    for fr in frames:
        cells = []
        for c in fr:
            if not isinstance(c, (list, tuple)) or len(c) < 8:
                stats['bad_cells'] += 1
                continue
            pat = int(c[0])
            if pat < 0:
                stats['neg_cells'] += 1
                continue
            if not cell_is_valid(pat, a1, a2, idx):
                stats['dropped_cells'] += 1
                key = (a['id'], pat, a1 if pat < 100 else a2)
                stats['dropped_examples'].append(key)
                continue
            if len(cells) >= MAX_CELLS:
                stats['capped_cells'] += 1
                continue
            cells.append(c)
        u8(len(cells))
        for c in cells:
            pat = int(c[0])
            x = int(c[1])
            y = int(c[2])
            scale = max(0, min(0xffff, int(c[3])))
            rot = int(c[4])
            mirror = 1 if c[5] else 0
            opacity = max(0, min(255, int(c[6])))
            blend = int(c[7])
            if blend < 0 or blend > 3:
                blend = 0
            u8(pat)
            i16(x)
            i16(y)
            u16(scale)
            i16(rot)
            u8(opacity)
            u8((mirror & 1) | ((blend & 3) << 1))
            stats['cells'] += 1
        stats['frames'] += 1
    return out


def main():
    check_only = '--check' in sys.argv[1:]
    anims = load_animations()
    idx = load_imgidx()
    stats = {
        'frames': 0, 'cells': 0, 'neg_cells': 0, 'bad_cells': 0,
        'dropped_cells': 0, 'capped_cells': 0, 'se_timings': 0,
        'dropped_examples': [],
    }
    body = bytearray()
    for a in anims:
        body += pack_record(a, idx, stats)
    total = 12 + len(body)
    out = bytearray()
    out += MAGIC
    out += struct.pack('<HHI', VERSION, len(anims), total)
    out += body
    assert len(out) == total
    sha = hashlib.sha256(out).hexdigest()

    # Validate that every sheet the runtime may request is registered.
    sheets = set()
    for a in anims:
        for k in ('animation1Name', 'animation2Name'):
            if a.get(k):
                sheets.add(a[k])
    missing = sorted(s for s in sheets if ('animations/' + s) not in idx)
    print('animations       : %d' % len(anims))
    print('frames           : %d' % stats['frames'])
    print('drawable cells   : %d (negative pattern cells skipped: %d)' %
          (stats['cells'], stats['neg_cells']))
    print('dropped cells    : %d (missing sheet / out of sheet grid); capped: %d; malformed: %d' %
          (stats['dropped_cells'], stats['capped_cells'], stats['bad_cells']))
    if stats['dropped_examples']:
        ex = {}
        for aid, pat, sheet in stats['dropped_examples']:
            ex.setdefault((aid, sheet), 0)
            ex[(aid, sheet)] += 1
        print('  dropped by animation/sheet:', ', '.join(
            'anim %d sheet %r x%d' % (aid, sh, n) for (aid, sh), n in sorted(ex.items())))
    print('timings with SE : %d (SE playback is not compiled)' % stats['se_timings'])
    print('sheets           : %d registered=%d missing=%s' % (
        len(sheets), len(sheets) - len(missing), missing or 'none'))
    print('anim.bin         : %d bytes, sha256=%s' % (total, sha))
    if check_only:
        print('--check: not writing')
        return 0
    os.makedirs(DATA, exist_ok=True)
    with open(OUT, 'wb') as f:
        f.write(out)
    print('wrote', OUT)
    return 0


if __name__ == '__main__':
    sys.exit(main())
