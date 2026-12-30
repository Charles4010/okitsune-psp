#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Compile event-page image direction/pattern into data/mapimg.bin.

The original RPG Maker MV event pages carry both an image name and the
sheet's initial direction/pattern (page.image.direction / .pattern).  Some
sheets are used as multi-row "character selectors": e.g. $HUTON row 0 is a
cat on a cushion while row 2 is the teacher; $5 row 3 is blank and rows 0-2
are the three evil spirits released from the bamboo tubes.  If direction is
not applied, events render the wrong row (wrong NPC, premature spirits).

Rotation/pattern are not part of the old OKMAP event block, so this small
sidecar is loaded separately by data.c.  Format (little-endian):

    "OKMI" u8 version=1 u16 nmap_count
    for each map:
        u16 map_id, u16 event_count
        for each event:
            u16 event_id, u8 page_count
            for each page: u8 image_direction, u8 image_pattern

Usage: python psp/tools/compile_map_images.py
"""
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import DATA, WWW


def main():
    src = os.path.join(WWW, 'data')
    maps = []
    for fn in os.listdir(src):
        m = re.fullmatch(r'Map(\d+)\.json', fn)
        if m:
            maps.append((int(m.group(1)), os.path.join(src, fn)))
    maps.sort()
    if not maps:
        raise SystemExit('no MapNNN.json under %s' % src)

    body = bytearray()
    count = 0
    for mid, path in maps:
        data = json.load(open(path, encoding='utf-8-sig'))
        events = [e for e in (data.get('events') or []) if e]
        body += struct.pack('<HH', mid, len(events))
        for ev in events:
            pages = [p for p in (ev.get('pages') or []) if p]
            body += struct.pack('<HB', int(ev.get('id', 0)) & 0xffff, len(pages) & 0xff)
            for page in pages:
                img = page.get('image') or {}
                direction = int(img.get('direction', 2) or 0) & 0xff
                pattern = int(img.get('pattern', 0) or 0) & 0xff
                body += bytes((direction, pattern))
        count += 1

    out = os.path.join(DATA, 'mapimg.bin')
    with open(out, 'wb') as f:
        f.write(b'OKMI' + bytes((1,)) + struct.pack('<H', count) + body)
    print('wrote %s: %d maps, %d bytes' % (out, count, 7 + len(body)))


if __name__ == '__main__':
    main()
