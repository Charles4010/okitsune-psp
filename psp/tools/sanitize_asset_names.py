# -*- coding: utf-8 -*-
"""Rename data assets to short, UMD-safe filenames for the real PSP.

Real PSP UMD filesystems reject special characters ($, %, !, brackets, commas,
spaces, hyphens, ...) AND very long filenames (observed: 34-byte name failed,
26-byte name worked; commercial UMDs max out at 30).  Any path component that
is not entirely [A-Za-z0-9_.] or longer than 30 bytes is replaced with
'_' + 8 lowercase hex FNV-1a hash of the original component + extension
(e.g. characters_$kohaku%(8).tex -> _33919376.tex).  All resulting names are
<= 30 bytes and use only [A-Za-z0-9_.].

The engine's data_path_safe() in psp/src/main.c applies the identical mapping
to paths under g_data_path, so logical resource names in the game data stay
unchanged.

Usage: python sanitize_asset_names.py <data_dir> [--apply] [--orig-map r2map.json] [--out-map out.json]
  --orig-map: JSON list of [current_physical_name, original_name] pairs, used
              when the tree was already renamed once with the earlier _XX map.
"""
import os, sys, json

SAFE = set(b'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.')

def fnv1a(buf):
    h = 2166136261
    for b in buf:
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return h

def comp_ok(comp):
    return 1 <= len(comp) <= 30 and all(b in SAFE for b in comp)

def short_comp(comp):
    ext = b''
    dot = comp.rfind(b'.')
    if dot > 0 and 1 <= len(comp) - dot - 1 <= 6 and all(b in SAFE for b in comp[dot+1:]):
        ext = comp[dot:]
    return ('_%08x' % fnv1a(comp)).encode('ascii') + ext

def phys_rel(rel):
    parts = rel.encode('utf-8').split(b'/')
    out = []
    for i, comp in enumerate(parts):
        if i < len(parts) - 1:
            if not comp_ok(comp):
                raise SystemExit('unsafe/long directory component: %r in %r' % (comp, rel))
            out.append(comp)
        else:
            out.append(comp if comp_ok(comp) else short_comp(comp))
    return b'/'.join(out).decode('ascii')

def main():
    root = os.path.abspath(sys.argv[1])
    apply = '--apply' in sys.argv
    orig_map = {}
    out_map = None
    for i, a in enumerate(sys.argv):
        if a == '--orig-map' and i + 1 < len(sys.argv):
            for cur, orig in json.load(open(sys.argv[i+1], encoding='utf-8')):
                orig_map[cur] = orig
        if a == '--out-map' and i + 1 < len(sys.argv):
            out_map = sys.argv[i+1]
    files = []
    for dp, dn, fn in os.walk(root):
        for f in fn:
            rel = os.path.relpath(os.path.join(dp, f), root).replace(os.sep, '/')
            files.append(rel)
    mapping = {}
    seen = {}
    collisions = []
    for cur in files:
        orig = orig_map.get(cur, cur)
        new = phys_rel(orig)
        if new != cur:
            mapping[cur] = new
        low = new.lower()
        if low in seen:
            collisions.append((cur, new, seen[low]))
        seen[low] = cur
    print('root:', root)
    print('files:', len(files), 'to rename:', len(mapping), 'collisions:', len(collisions))
    for c in collisions[:10]: print('  COLLISION', c)
    if collisions: sys.exit(2)
    for cur, new in list(mapping.items())[:8]:
        print('  %s  ->  %s  (orig %s)' % (cur, new, orig_map.get(cur, cur)))
    if out_map:
        json.dump([[cur, new, orig_map.get(cur, cur)] for cur, new in mapping.items()],
                  open(out_map, 'w', encoding='utf-8'), ensure_ascii=False, indent=0)
    if not apply:
        print('dry run only; pass --apply to rename')
        return
    bydir = {}
    for cur, new in mapping.items():
        d = os.path.dirname(cur)
        bydir.setdefault(d, []).append((os.path.basename(cur), os.path.basename(new)))
    for d, items in bydir.items():
        dp = os.path.join(root, d.replace('/', os.sep)) if d else root
        temps = []
        for i, (src, dst) in enumerate(items):
            tmp = '.oktmp_%d_%d' % (os.getpid(), i)
            os.rename(os.path.join(dp, src), os.path.join(dp, tmp))
            temps.append((tmp, dst))
        for tmp, dst in temps:
            os.rename(os.path.join(dp, tmp), os.path.join(dp, dst))
    print('renamed', len(mapping), 'files')

if __name__ == '__main__':
    main()