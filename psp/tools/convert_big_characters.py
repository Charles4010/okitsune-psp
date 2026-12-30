#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Split multi-tile character sheets into per-cell textures.

Why: `convert_tex.py` shrinks a whole character sheet that exceeds 512px.
For multi-tile sheets this also shrinks every cell: `$ta.png` is 1296x1344
(3x4 cells of 432x336 MV px -> 288x224 px at 2/3 scale, i.e. 9x7 tiles),
but it was compressed to 165x128 cells, so the four `$ta` rice-field events
on map7 only covered small patches.  YUGE.png (map14 hot spring) has the
same problem.  Normal small-character sheets fit within 512px and are left
untouched.

Solution: for small candidate sheets ($ta, 3x4) emit every cell; for large
sheets (YUGE, 12x8) emit every cell a map can show and point the remaining
cells at the first used cell.  The imgidx entry then has
npieces == ncols*nrows; src/mapscene.c detects that convention and selects
the per-cell piece by (row, col).  The runtime's stopped-character pattern
reset (pattern 1) means the referenced set must include that neutral frame,
not just the page's literal pattern 0 -- otherwise the field flickers to an
empty fallback cell after ~0.4 s.

Run after convert_tex.py (and before parallax re-chunking):
    python psp/tools/convert_big_characters.py [--apply]
Without --apply it only prints the plan.  Old textures and imgidx are backed
up under work/bigchar_backup_<date>/.
"""
import glob
import json
import math
import os
import re
import shutil
import sys
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import DATA, WORK, WWW
from sanitize_asset_names import phys_rel
from convert_tex import write_tex, SCALE_FIX

TEX = os.path.join(DATA, 'tex')
CHARS = os.path.join(WORK, 'img', 'characters')
IMGIDX = os.path.join(DATA, 'imgidx.bin')
BACKUP = os.path.join(WORK, 'bigchar_backup_20261230')
PLACEHOLDER = 'characters_zz_cell.tex'
THRESH = 128


def pow2_up(v):
    p = 1
    while p < v:
        p <<= 1
    return p


def sheet_info(fn):
    """Return (cframes, big, ncols, nrows, mv_w, mv_h, cw, ch)."""
    im = Image.open(os.path.join(CHARS, fn))
    w, h = im.size
    m = re.search(r'%\((\d+)\)', fn)
    cf = int(m.group(1)) if m else 3
    if cf < 1:
        cf = 3
    prefix = re.match(r'^[!$]+', fn)
    big = bool(prefix and '$' in prefix.group(0))
    ncols = cf if big else cf * 4
    nrows = 4 if big else 8
    cw = max(1, int(round((w / ncols) * 2.0 / 3.0)))
    ch = max(1, int(round((h / nrows) * 2.0 / 3.0)))
    return cf, big, ncols, nrows, w, h, cw, ch


def used_cells(base, cf, big, ncols, nrows):
    """Cells referenced by any original map event page (same math as runtime)."""
    used = {(0, 0)}
    for path in sorted(glob.glob(os.path.join(WWW, 'data', 'Map[0-9][0-9][0-9].json'))):
        try:
            m = json.load(open(path, encoding='utf-8-sig'))
        except Exception:
            continue
        for e in m.get('events') or []:
            if not isinstance(e, dict):
                continue
            for p in e.get('pages') or []:
                if not isinstance(p, dict):
                    continue
                img = p.get('image') or {}
                if img.get('characterName') != base:
                    continue
                # Any pattern (0..cf-1) and any of the 4 facing rows can be
                # shown for this character block: walking cycles through the
                # patterns, stopped events reset to pattern 1, and action
                # triggers turn the event toward the player.
                if big:
                    for pat in range(cf):
                        for row in range(4):
                            used.add((pat, row))
                else:
                    ci = int(img.get('characterIndex') or 0)
                    for pat in range(cf):
                        for row in range(4):
                            col = (ci % 4) * cf + pat
                            rr = (ci // 4) * 4 + row
                            if 0 <= col < ncols and 0 <= rr < nrows:
                                used.add((col, rr))
    return used


def main():
    apply = '--apply' in sys.argv[1:]
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from rechunk_parallax_t8 import parse_imgidx, write_imgidx
    entries = parse_imgidx()
    by_name = {e['name']: e for e in entries}
    candidates = []
    for path in sorted(glob.glob(os.path.join(CHARS, '*.png'))):
        fn = os.path.basename(path)
        base = fn[:-4]
        try:
            cf, big, ncols, nrows, mw, mh, cw, ch = sheet_info(fn)
        except Exception:
            continue
        sw = int(round(mw * 2.0 / 3.0))
        sh = int(round(mh * 2.0 / 3.0))
        # Only sheets that convert_tex would shrink, and whose cells are multi-tile.
        if (sw <= 512 and sh <= 512) or (cw <= THRESH and ch <= THRESH):
            continue
        candidates.append((fn, base, cf, big, ncols, nrows, mw, mh, cw, ch))
    print('candidates:')
    for c in candidates:
        print('  %-24s big=%s %dx%dx%d mv=%dx%d cell=%dx%d' %
              (c[0], c[3], c[4], c[5], 0, c[6], c[7], c[8], c[9]))
    if not candidates:
        print('nothing to do')
        return
    if not apply:
        print('run with --apply to write')
        return
    for d in (BACKUP, TEX):
        os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(BACKUP, 'imgidx.bin')):
        shutil.copy2(IMGIDX, os.path.join(BACKUP, 'imgidx.bin'))
    # transparent placeholder
    ph_path = os.path.join(TEX, phys_rel(PLACEHOLDER))
    if not os.path.exists(ph_path):
        ph = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
        write_tex(ph_path, ph, 16, 16, SCALE_FIX, SCALE_FIX)
    old_files = set()
    new_files = set()
    for fn, base, cf, big, ncols, nrows, mw, mh, cw, ch in candidates:
        key = 'characters/' + base
        e = by_name.get(key)
        if not e:
            print('WARN no imgidx entry for', key)
            continue
        for (ofn, _, _) in e['pieces']:
            old_files.add(ofn)
        # Small multi-tile sheets (e.g. `$ta`, 3x4 = 12 cells) are cheap to
        # store completely, so every pattern/direction the engine can select
        # exists.  The runtime resets stopped characters to pattern 1 (MV's
        # neutral frame), so generating only the page's pattern 0 was wrong:
        # the field snapped to an unreferenced cell after ~0.4 s.  Large sheets
        # (YUGE, 96 cells) only store referenced cells and map the rest to the
        # first used cell as a safe fallback.
        if ncols * nrows <= 16:
            used = {(c, r) for r in range(nrows) for c in range(ncols)}
        else:
            used = used_cells(base, cf, big, ncols, nrows)
        used = sorted(used)
        fallback = used[0] if used else (0, 0)
        im = Image.open(os.path.join(CHARS, fn)).convert('RGBA')
        pcs = []
        for r in range(nrows):
            for c in range(ncols):
                if (c, r) in used:
                    lfn = 'characters_%s_c%d_r%d.tex' % (base, c, r)
                    phys = os.path.join(TEX, phys_rel(lfn))
                    x0 = int(round(c * mw / float(ncols)))
                    x1 = int(round((c + 1) * mw / float(ncols)))
                    y0 = int(round(r * mh / float(nrows)))
                    y1 = int(round((r + 1) * mh / float(nrows)))
                    crop = im.crop((x0, y0, x1, y1)).resize((cw, ch), Image.NEAREST)
                    canvas = Image.new('RGBA', (pow2_up(cw), pow2_up(ch)), (0, 0, 0, 0))
                    canvas.paste(crop, (0, 0))
                    write_tex(phys, canvas, cw, ch, SCALE_FIX, SCALE_FIX)
                    pcs.append((lfn, c, r))
                    new_files.add(lfn)
                else:
                    # point at the fallback cell (written once, referenced
                    # repeatedly) instead of a transparent placeholder
                    pcs.append(('characters_%s_c%d_r%d.tex' % (base, fallback[0], fallback[1]), c, r))
        e['cellw'] = cw
        e['cellh'] = ch
        e['pieces'] = pcs
        print('updated %-24s %dx%d = %d pieces, used=%s' %
              (key, cw, ch, len(pcs), sorted(used)))
    # files still referenced by any entry
    referenced = set()
    for e in entries:
        for (pfn, _, _) in e['pieces']:
            referenced.add(pfn)
    if PLACEHOLDER not in referenced:      # fallback now points at used cells
        try:
            zzp = os.path.join(TEX, phys_rel(PLACEHOLDER))
        except SystemExit:
            zzp = os.path.join(TEX, PLACEHOLDER)
        if os.path.exists(zzp):
            os.remove(zzp)
    removed = 0
    for ofn in sorted(old_files):
        if ofn in new_files or ofn in referenced:
            continue
        # backup then remove old physical file
        try:
            src = os.path.join(TEX, phys_rel(ofn))
        except SystemExit:
            src = os.path.join(TEX, ofn)
        if os.path.exists(src):
            b = os.path.join(BACKUP, os.path.basename(src))
            if not os.path.exists(b):
                shutil.copy2(src, b)
            os.remove(src)
            removed += 1
    write_imgidx(entries, IMGIDX)
    print('wrote', IMGIDX, os.path.getsize(IMGIDX), 'bytes; removed old tex:', removed,
          '; new tex:', len(new_files), '; placeholder:', os.path.basename(ph_path))


if __name__ == '__main__':
    main()
