# -*- coding: utf-8 -*-
"""Convert full-screen picture/parallax .tex textures to PSP RGBA4444 (fmt=1).

The real PSP GE samples textures from main RAM extremely slowly: one full-screen
RGBA8888 quad cost ~50 ms of sceGuSync.  The engine uploads fmt=1 (4444) and fmt=0
(T8) textures into VRAM; this tool converts every pictures_*.tex and
parallaxes_*.tex from fmt=2 (8888) to fmt=1 (4444), halving size/bandwidth so
the active sets fit in the 1.2 MB VRAM arena (5650 framebuffers).

Usage: python convert_tex_4444.py <psp/data> [--apply] [--orig-map map.json]
                                  [--backup-dir dir]
"""
import os, sys, json, shutil, struct

def load_name_map(path):
    m = {}
    if not path: return m
    for row in json.load(open(path, encoding='utf-8')):
        if len(row) == 3:
            old, new, orig = row
            m[new] = orig; m[old] = orig
        elif len(row) == 2:
            cur, orig = row; m[cur] = orig
    return m

def pack4444(r, g, b, a):
    # PSP RGBA4444: bit15..12=A, 11..8=B, 7..4=G, 3..0=R (little-endian word).
    r4 = (r * 15 + 127) // 255; g4 = (g * 15 + 127) // 255
    b4 = (b * 15 + 127) // 255; a4 = (a * 15 + 127) // 255
    return (a4 << 12) | (b4 << 8) | (g4 << 4) | r4

def main():
    root = os.path.abspath(sys.argv[1])
    apply = '--apply' in sys.argv
    name_map_path = backup = None
    for i, a in enumerate(sys.argv):
        if a == '--orig-map' and i + 1 < len(sys.argv): name_map_path = sys.argv[i+1]
        if a == '--backup-dir' and i + 1 < len(sys.argv): backup = sys.argv[i+1]
    orig_map = load_name_map(name_map_path)
    texdir = os.path.join(root, 'tex')
    converted = already = skipped = 0
    before = after = 0
    for f in sorted(os.listdir(texdir)):
        rel = 'tex/' + f
        orig = orig_map.get(rel, rel)
        base = os.path.basename(orig)
        if not (base.startswith('pictures_') or base.startswith('parallaxes_')):
            continue
        p = os.path.join(texdir, f)
        b = open(p, 'rb').read()
        if len(b) < 1052 or b[:4] != b'OKTX':
            print('SKIP bad magic/size', f); skipped += 1; continue
        fmt = b[8]
        if fmt == 1:
            already += 1; continue
        if fmt != 2:
            print('SKIP unexpected fmt', fmt, f); skipped += 1; continue
        w, h = struct.unpack_from('<HH', b, 22)
        need = 1052 + w * h * 4
        if len(b) != need:
            print('SKIP size mismatch', f, len(b), need); skipped += 1; continue
        before += len(b)
        out = bytearray(b[:1052])
        out[8] = 1  # fmt = 4444
        px = b[1052:]
        n = w * h
        # pack into a 2-byte-per-pixel tail
        tail = bytearray(n * 2)
        for i in range(n):
            r, g, bl, a = px[i*4], px[i*4+1], px[i*4+2], px[i*4+3]
            v = pack4444(r, g, bl, a)
            tail[i*2] = v & 0xff; tail[i*2+1] = v >> 8
        out += tail
        after += len(out)
        converted += 1
        if apply:
            if backup:
                bp = os.path.join(backup, rel)
                os.makedirs(os.path.dirname(bp), exist_ok=True)
                if not os.path.exists(bp): shutil.copy2(p, bp)
            tmp = p + '.tmp4444'
            open(tmp, 'wb').write(out)
            os.replace(tmp, p)
    print('root:', root)
    print('converted:', converted, 'already4444:', already, 'skipped:', skipped,
          'bytes:', before, '->', after, 'saved:', before - after)
    if not apply: print('dry run only; pass --apply to rewrite files')

if __name__ == '__main__':
    main()