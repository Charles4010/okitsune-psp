#!/usr/bin/env python3
"""Patch a PSP v2 save (OKSA v2) for testing or for building progress checkpoints."""
import argparse, json, struct, pathlib
BASE_SIZE = 4350
MAX_SELF_EVENTS = 400

def load(path):
    b = pathlib.Path(path).read_bytes()
    assert b[:4] == b'OSAK', 'bad magic'
    ver = struct.unpack_from('<H', b, 4)[0]
    assert ver == 2, f'need v2 save, got {ver}'
    d = {}
    d['mapId'], d['x'], d['y'], d['dir'] = struct.unpack_from('<HHHB', b, 6)
    off = 14; d['switches'] = bytearray(b[off:off+512]); off += 512
    d['variables'] = list(struct.unpack_from('<256i', b, off)); off += 1024
    d['gold'] = struct.unpack_from('<i', b, off)[0]; off += 4
    d['party_n'] = struct.unpack_from('<i', b, off)[0]; off += 4
    d['party'] = bytearray(b[off:off+8*252]); off += 8*252
    d['items'] = list(struct.unpack_from('<256H', b, off)); off += 512
    d['weapons'] = bytearray(b[off:off+128]); off += 128
    d['armors'] = bytearray(b[off:off+128]); off += 128
    d['steps'] = struct.unpack_from('<i', b, off)[0]; off += 4
    d['playtime'] = struct.unpack_from('<i', b, off)[0]; off += 4
    assert off == BASE_SIZE, off
    count = struct.unpack_from('<H', b, off)[0]; off += 2
    d['selfswitches'] = {}
    for _ in range(count):
        mid = struct.unpack_from('<H', b, off)[0]; off += 2
        raw = b[off:off+MAX_SELF_EVENTS*4]; off += MAX_SELF_EVENTS*4
        d['selfswitches'][mid] = bytearray(raw)
    assert off == len(b), (off, len(b))
    return d

def save(d, path):
    out = bytearray()
    out += b'OSAK' + struct.pack('<H', 2)
    out += struct.pack('<HHHB', d['mapId'], d['x'], d['y'], d['dir']) + b'\x00'
    out += bytes(d['switches'])
    out += b''.join(struct.pack('<i', int(v)) for v in d['variables'])
    out += struct.pack('<i', int(d['gold']))
    out += struct.pack('<i', int(d['party_n']))
    out += bytes(d['party'])
    out += b''.join(struct.pack('<H', int(v)) for v in d['items'])
    out += bytes(d['weapons']) + bytes(d['armors'])
    out += struct.pack('<i', int(d['steps']))
    out += struct.pack('<i', int(d['playtime']))
    maps = [(mid, raw) for mid, raw in sorted(d['selfswitches'].items()) if any(raw)]
    out += struct.pack('<H', len(maps))
    for mid, raw in maps:
        out += struct.pack('<H', mid) + bytes(raw)
    pathlib.Path(path).write_bytes(out)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src'); ap.add_argument('dst'); ap.add_argument('overrides')
    a = ap.parse_args()
    d = load(a.src)
    ov = json.loads(pathlib.Path(a.overrides).read_text(encoding='utf-8-sig'))
    for k in ('mapId','x','y','dir','gold','steps','playtime','party_n'):
        if k in ov: d[k] = ov[k]
    for s in ov.get('switches_on', []): d['switches'][int(s)] = 1
    for s in ov.get('switches_off', []): d['switches'][int(s)] = 0
    for k, v in ov.get('vars', {}).items(): d['variables'][int(k)] = int(v)
    for k, v in ov.get('items', {}).items(): d['items'][int(k)] = int(v)
    for key, val in ov.get('selfswitches', {}).items():
        mid, ev, ch = key.split(',')
        mid, ev = int(mid), int(ev)
        raw = d['selfswitches'].setdefault(mid, bytearray(MAX_SELF_EVENTS*4))
        raw[ev*4 + 'ABCD'.index(ch)] = 1 if val else 0
    save(d, a.dst)
    on = [i for i,v in enumerate(d['switches']) if v]
    print('wrote', a.dst, 'map', d['mapId'], d['x'], d['y'], 'dir', d['dir'], 'gold', d['gold'], 'items', [(i,c) for i,c in enumerate(d['items']) if c], 'selfsw maps', len([1 for r in d['selfswitches'].values() if any(r)]))

if __name__ == '__main__': main()
