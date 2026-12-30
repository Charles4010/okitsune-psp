#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Compile the `[対象者]` / `[非対象者]` event flags into data/target.bin.

The original field-combat scripts (Common Events 7 "対象者取得" and 8
"非対象者取得") test `$dataMap.events[id].note.indexOf("[対象者]")`.  Our
compiled OKMAP format does not carry event notes, so this tiny sidecar stores
the two boolean flags per affected event:

    char  magic[4] = "OKTG"
    u16   version  = 1
    u16   count
    record[count]:
        u16 map_id
        u16 event_id
        u8  flags        bit0 = [対象者], bit1 = [非対象者]

src/data.c loads the table once per map in map_load() and fills
MapEvent.tgt, which Common Events 7/8 use to arm the target event
(self switch A) or switch 5.

Run:  python tools/compile_target_flags.py
"""
import glob
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PSP = os.path.dirname(HERE)
WWW = os.environ.get('OKITSUNE_WWW_DIR', r'E:\Games\古今东西狐狸物语\www')
DATA = os.environ.get('OKITSUNE_DATA_DIR', os.path.join(PSP, 'data'))
OUT = os.path.join(DATA, 'target.bin')

TARGET = '[対象者]'
NON_TARGET = '[非対象者]'


def main():
    recs = []
    for path in sorted(glob.glob(os.path.join(WWW, 'data', 'Map[0-9][0-9][0-9].json'))):
        mid = int(os.path.basename(path)[3:6])
        m = json.load(open(path, encoding='utf-8-sig'))
        for e in m.get('events') or []:
            if not isinstance(e, dict):
                continue
            note = e.get('note') or ''
            flags = 0
            if TARGET in note:
                flags |= 1
            if NON_TARGET in note:
                flags |= 2
            if flags:
                recs.append((mid, int(e['id']), flags))
    recs.sort()
    out = bytearray(b'OKTG') + struct.pack('<HH', 1, len(recs))
    for mid, eid, flags in recs:
        out += struct.pack('<HHB', mid, eid, flags)
    with open(OUT, 'wb') as f:
        f.write(out)
    nt = sum(1 for r in recs if r[2] & 1)
    nn = sum(1 for r in recs if r[2] & 2)
    print('target.bin: %d events (%d 対象者, %d 非対象者), %d bytes -> %s'
          % (len(recs), nt, nn, len(out), OUT))


if __name__ == '__main__':
    main()
