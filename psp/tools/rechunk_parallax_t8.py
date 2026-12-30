#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Re-chunk T8 parallax textures from 512x512 pieces to 512x128 strips.

Why: with the original 1024x576 framing (683x384 world pixels at 32px tiles)
a viewport can intersect 3 columns x 2 rows = 6 of the old 512x512 T8 pieces
(1.5 MB plus palettes), which does not fit the 1.5 MB VRAM texture area
together with UI pictures, and made pieces fall back to slow main RAM.
Splitting each piece vertically into four 512x128 strips means the same view
only needs at most 3 columns x 4 rows = 12 strips (about 0.8 MB including
palettes), so all visible parallax stays in VRAM.

The imgidx entry keeps the same cell/mv fields, but piece row offsets pr0
count 128px rows instead of 512px rows.  New piece filenames are physical
UMD-safe names; old physical T8 files are backed up then removed from data.

Run after convert_parallax_t8.py:
    python psp/tools/rechunk_parallax_t8.py --check
    python psp/tools/rechunk_parallax_t8.py --apply
"""
import os
import re
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import DATA, WORK
from sanitize_asset_names import fnv1a, phys_rel

TEX = os.path.join(DATA, 'tex')
IMGIDX = os.path.join(DATA, 'imgidx.bin')
BACKUP = os.path.join(WORK, 'tex_parallax_rechunk_orig_20261230')
SLICE_H = 128
GRID_H = 512


def parse_imgidx():
    b = open(IMGIDX, 'rb').read()
    if b[:5] != b'OKIDX':
        raise SystemExit('bad imgidx magic')
    count = struct.unpack_from('<I', b, 5)[0]
    p = 9
    entries = []
    for _ in range(count):
        nl = struct.unpack_from('<H', b, p)[0]; p += 2
        name = b[p:p + nl].decode('utf-8'); p += nl
        cw, ch, mw, mh, np = struct.unpack_from('<HHHHH', b, p); p += 10
        pcs = []
        for _j in range(np):
            fl = struct.unpack_from('<H', b, p)[0]; p += 2
            fn = b[p:p + fl].decode('utf-8'); p += fl
            c0, r0 = struct.unpack_from('<HH', b, p); p += 4
            pcs.append((fn, c0, r0))
        entries.append({'name': name, 'cellw': cw, 'cellh': ch,
                        'mv_w': mw, 'mv_h': mh, 'pieces': pcs})
    if p != len(b):
        raise SystemExit('imgidx has trailing bytes: %d/%d' % (p, len(b)))
    return entries


def wstr(out, s):
    bb = s.encode('utf-8')
    out += struct.pack('<H', len(bb)) + bb
    return out


def write_imgidx(entries, path):
    out = bytearray(b'OKIDX') + struct.pack('<I', len(entries))
    for e in entries:
        out = wstr(out, e['name'])
        out += struct.pack('<HHHHH', e['cellw'], e['cellh'], e['mv_w'], e['mv_h'], len(e['pieces']))
        for fn, c0, r0 in e['pieces']:
            out = wstr(out, fn)
            out += struct.pack('<HH', c0, r0)
    with open(path, 'wb') as f:
        f.write(out)


def resolve(fn):
    """Return (actual_path, physical_name) for an imgidx piece name."""
    p = os.path.join(TEX, fn)
    if os.path.exists(p):
        return p, fn
    ph = phys_rel(fn)
    p = os.path.join(TEX, ph)
    if os.path.exists(p):
        return p, ph
    return None, None


def main():
    apply = '--apply' in sys.argv
    entries = parse_imgidx()
    par = [e for e in entries if e['name'].startswith('parallaxes/')]
    max_old = max(len(e['pieces']) for e in par)
    # Detect an already re-chunked tree conservatively.
    sample_heights = []
    for e in par[:3]:
        for fn, c0, r0 in e['pieces'][:2]:
            path, phys = resolve(fn)
            if path:
                h = struct.unpack_from('<H', open(path, 'rb').read(28), 24)[0]
                sample_heights.append(h)
    if max_old > 32 and sample_heights and max(sample_heights) <= SLICE_H:
        print('parallax already re-chunked (max pieces=%d, sample heights=%s); nothing to do'
              % (max_old, sample_heights))
        return

    new_entries = []
    old_files = set()
    new_files = set()
    other_files = set()
    n_slices = 0
    max_new = 0
    largest = []
    for e in entries:
        if not e['name'].startswith('parallaxes/'):
            for fn, c0, r0 in e['pieces']:
                path, phys = resolve(fn)
                if path:
                    other_files.add(os.path.realpath(path))
            new_entries.append(e)
            continue
        npc = []
        for fn, c0, r0 in e['pieces']:
            path, phys = resolve(fn)
            if not path:
                raise SystemExit('missing piece %s in %s' % (fn, e['name']))
            old_files.add(os.path.realpath(path))
            b = open(path, 'rb').read()
            if b[:4] != b'OKTX':
                raise SystemExit('bad tex %s' % path)
            fmt = b[8]
            w, h = struct.unpack_from('<HH', b, 22)
            if fmt != 0:
                raise SystemExit('piece %s is fmt %d, run convert_parallax_t8.py first'
                                 % (phys, fmt))
            if len(b) != 28 + 1024 + w * h:
                raise SystemExit('unexpected T8 size %s' % phys)
            if h > GRID_H:
                raise SystemExit('piece height %d > %d' % (h, GRID_H))
            pal = b[28:1052]
            idx = b[1052:]
            ns = (h + SLICE_H - 1) // SLICE_H
            for s in range(ns):
                y0 = s * SLICE_H
                sh = min(SLICE_H, h - y0)
                hsh = fnv1a((phys + '#' + str(s)).encode('utf-8')) & 0xffffffff
                newfn = '_%08x_%d.tex' % (hsh, s)
                if len(newfn) > 30 or not re.fullmatch(r'[A-Za-z0-9_.]+', newfn):
                    raise SystemExit('bad generated name %s' % newfn)
                if newfn in new_files:
                    raise SystemExit('collision %s' % newfn)
                new_files.add(newfn)
                hdr = bytearray(b[:28])
                struct.pack_into('<H', hdr, 24, sh)
                out = bytes(hdr) + pal + idx[y0 * w:(y0 + sh) * w]
                if apply:
                    with open(os.path.join(TEX, newfn), 'wb') as f:
                        f.write(out)
                npc.append((newfn, c0, r0 * (GRID_H // SLICE_H) + s))
                n_slices += 1
        e2 = dict(e)
        e2['pieces'] = npc
        new_entries.append(e2)
        max_new = max(max_new, len(npc))
        largest.append((len(npc), e['name']))
    largest.sort(reverse=True)

    print('parallax entries=%d old pieces=%d new pieces=%d max new=%d'
          % (len(par), sum(len(e['pieces']) for e in par), n_slices, max_new))
    print('largest:', largest[:5])
    print('old physical files=%d; new files=%d; other referenced=%d'
          % (len(old_files), len(new_files), len(other_files)))
    if not apply:
        print('dry run; use --apply to write')
        return

    os.makedirs(BACKUP, exist_ok=True)
    for p in sorted(old_files):
        dst = os.path.join(BACKUP, os.path.basename(p))
        if not os.path.exists(dst):
            shutil.copy2(p, dst)
    shutil.copy2(IMGIDX, os.path.join(BACKUP, 'imgidx.bin'))
    tmp = IMGIDX + '.new'
    write_imgidx(new_entries, tmp)
    os.replace(tmp, IMGIDX)
    # Old logical pieces are no longer referenced once imgidx is replaced.
    keep = new_files | {os.path.basename(x) for x in other_files}
    removed = 0
    for p in sorted(old_files):
        if os.path.basename(p) not in keep and os.path.exists(p):
            os.remove(p)
            removed += 1
    print('backup:', BACKUP, '; removed old files:', removed)
    print('imgidx rewritten:', IMGIDX, os.path.getsize(IMGIDX), 'bytes')


if __name__ == '__main__':
    main()
