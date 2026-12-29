#!/usr/bin/env python3
# Build a PSP v2 save at the end-of-day 2026-12-29 original-play progress point.
import json, struct, sys, pathlib
ROOT = pathlib.Path(__file__).resolve().parents[1]
prog = json.loads((ROOT / 'work' / 'orig_progress_end_20261229.json').read_text(encoding='utf-8-sig'))
ssj = json.loads((ROOT / 'work' / 'orig_selfswitches_end_20261229.json').read_text(encoding='utf-8-sig'))
tpl = bytearray((ROOT / 'work' / 'ms0_save00_early_20261229.bin').read_bytes())
assert len(tpl) == 4350 and tpl[:4] == b'OSAK' and struct.unpack_from('<H', tpl, 4)[0] == 1
assert len(prog['switches']) == 512 and len(prog['variables']) == 256
out = bytearray()
out += b'OSAK' + struct.pack('<H', 2)
out += struct.pack('<HHHB', prog['mapId'], prog['x'], prog['y'], prog['dir']) + b'\x00'
out += bytes(1 if v else 0 for v in prog['switches'])
out += b''.join(struct.pack('<i', int(v)) for v in prog['variables'])
out += struct.pack('<i', int(prog['gold']))
out += struct.pack('<i', 1)  # party_n = 1 (template actor 1 / コハク)
party_block = bytes(tpl[6 + 8 + 512 + 1024 + 4 + 4 : 6 + 8 + 512 + 1024 + 4 + 4 + 8 * 252])
assert len(party_block) == 8 * 252
out += party_block
items = [0] * 256
for iid, name, cnt in prog['items']:
    items[int(iid)] = int(cnt)
out += b''.join(struct.pack('<H', n) for n in items)
out += b'\x00' * (64 * 2)  # weapons
out += b'\x00' * (64 * 2)  # armors
out += struct.pack('<i', int(prog.get('steps', 0)))
out += struct.pack('<i', int(ssj.get('playtime', 0)))
# v2 extension: map-keyed self switches, 400 events x 4 letters
maps = {}
for key in ssj['selfSwitches']:
    mid, ev, ch = key.split(',')
    mid, ev = int(mid), int(ev)
    maps.setdefault(mid, bytearray(400 * 4))[ev * 4 + ('ABCD'.index(ch))] = 1
out += struct.pack('<H', len(maps))
for mid in sorted(maps):
    out += struct.pack('<H', mid)
    out += bytes(maps[mid])
dst = ROOT / 'dist' / 'progress_20261229'
dst.mkdir(parents=True, exist_ok=True)
(dst / 'save00.bin').write_bytes(out)
print('wrote', dst / 'save00.bin', 'size', len(out), 'maps', {k: sum(1 for b in v if b) for k, v in maps.items()})
# Round-trip check of base fields and extension
assert len(out) == 4350 + 2 + len(maps) * (2 + 1600), len(out)
assert struct.unpack_from('<HHHB', out, 6) == (prog['mapId'], prog['x'], prog['y'], prog['dir'])
assert struct.unpack_from('<i', out, 6 + 8 + 512 + 1024)[0] == prog['gold']
print('roundtrip base ok; switches on:', [i for i, v in enumerate(prog['switches']) if v])
print('vars:', [(i, v) for i, v in enumerate(prog['variables']) if v])
print('items:', prog['items'], 'steps', prog['steps'], 'playtime', ssj.get('playtime'))