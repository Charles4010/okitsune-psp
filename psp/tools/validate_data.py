# -*- coding: utf-8 -*-
"""Validate compiled binaries by re-reading them with the same layout the C code uses."""
import struct, os, sys

DATA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'data')

class R:
    def __init__(self, b):
        self.b = b
        self.p = 0
    def u8(self):
        v = self.b[self.p]; self.p += 1; return v
    def u16(self):
        v = struct.unpack_from('<H', self.b, self.p)[0]; self.p += 2; return v
    def u32(self):
        v = struct.unpack_from('<I', self.b, self.p)[0]; self.p += 4; return v
    def i8(self):
        v = struct.unpack_from('<b', self.b, self.p)[0]; self.p += 1; return v
    def i16(self):
        v = struct.unpack_from('<h', self.b, self.p)[0]; self.p += 2; return v
    def f32(self):
        v = struct.unpack_from('<f', self.b, self.p)[0]; self.p += 4; return v
    def varint(self):
        v = sh = 0
        while True:
            b = self.u8()
            v |= (b & 0x7f) << sh
            sh += 7
            if not (b & 0x80):
                break
        return v
    def s(self):
        n = self.u32()
        v = self.b[self.p:self.p + n].decode('utf-8', 'replace')
        self.p += n
        return v
    def param(self):
        t = self.u8()
        if t == 0: return self.varint()
        if t == 1: return self.f32()
        if t == 2: return self.u8()
        if t == 3: return self.s()
        if t == 4:
            n = self.u32()
            return [self.param() for _ in range(n)]
        if t == 5: return None
        if t == 6:
            n = self.u32()
            d = {}
            for _ in range(n):
                k = self.s()
                d[k] = self.param()
            return d
        raise ValueError('bad param type %d' % t)
    def left(self):
        return len(self.b) - self.p

def check_sys():
    b = open(os.path.join(DATA, 'sys.bin'), 'rb').read()
    assert b[:5] == b'OKSYS', b[:8]
    r = R(b); r.p = 5
    title = r.s(); cur = r.s()
    sm, sx, sy = r.u16(), r.u16(), r.u16()
    msw, mvar = r.u16(), r.u16()
    t1 = r.s()
    tn = r.s(); r.i8(); r.u16(); r.u8()
    for _ in range(24):
        r.s(); r.i8(); r.u16(); r.u8()
    for _ in range(10): r.s()
    for _ in range(10): r.s()
    for _ in range(10): r.s()
    for _ in range(30): r.s()
    nm = r.u16()
    for _ in range(nm):
        r.s(); r.s()
    for _ in range(6): r.u8()
    for _ in range(4): r.i8()
    r.s(); r.s()
    pn = r.u8()
    for _ in range(pn): r.u16()
    print('sys.bin OK: title=%r currency=%r start=%d,%d,%d sw=%d var=%d left=%d' %
          (title, cur, sm, sx, sy, msw, mvar, r.left()))

def check_db():
    b = open(os.path.join(DATA, 'db.bin'), 'rb').read()
    assert b[:4] == b'OKDB', b[:8]
    r = R(b); r.p = 5
    na = r.u16()
    for _ in range(na):
        r.u16(); r.s(); r.s(); r.u16(); r.u16(); r.u16()
        for _ in range(5): r.u16()
        r.s(); r.u8(); r.s(); r.u8(); r.s()
    nc = r.u16()
    for _ in range(nc):
        r.u16(); r.s()
        for _ in range(8 * 99): r.u16()
        nl = r.u16()
        for _ in range(nl): r.u16(); r.u16()
        for _ in range(4): r.u16()
    nsk = r.u16()
    for _ in range(nsk):
        r.u16(); r.s(); r.u16(); r.s(); r.u16(); r.u16(); r.u8(); r.u8()
        r.u8(); r.u8(); r.s(); r.u8(); r.u8()
        ne = r.u16()
        for _ in range(ne): r.u16(); r.u16(); r.f32(); r.f32()
    ni = r.u16()
    for _ in range(ni):
        r.u16(); r.s(); r.u16(); r.s(); r.u32(); r.u8(); r.u8(); r.u8()
        r.u8(); r.u8(); r.s(); r.u8(); r.u8()
        ne = r.u16()
        for _ in range(ne): r.u16(); r.u16(); r.f32(); r.f32()
    for _ in range(2):
        nw = r.u16()
        for _ in range(nw):
            r.u16(); r.s(); r.u16(); r.s(); r.u32(); r.u16()
            for _ in range(8): r.i16()
            nt = r.u16()
            for _ in range(nt): r.u16(); r.u16(); r.f32()
    ne_ = r.u16()
    for _ in range(ne_):
        r.u16(); r.s(); r.s(); r.u8()
        for _ in range(8): r.u32()
        r.u32(); r.u32()
        nd = r.u8()
        for _ in range(nd): r.u8(); r.u16(); r.u8()
        na2 = r.u8()
        for _ in range(na2): r.u16(); r.u8(); r.u8(); r.f32(); r.f32()
    nt_ = r.u16()
    for _ in range(nt_):
        r.u16(); r.s()
        nm = r.u8()
        for _ in range(nm): r.u16(); r.u16(); r.u16(); r.u8()
        npg = r.u8()
        for _ in range(npg):
            r.u8(); r.u8(); r.u16(); r.u16(); r.u8(); r.u16(); r.u8(); r.u8()
            r.u16(); r.u8(); r.u8(); r.u16(); r.u8()  # ... switch_id, span
            nl = r.u32()
            for _ in range(nl):
                r.u16(); r.u8()
                npr = r.u8()
                for _ in range(npr): r.param()
    ns = r.u16()
    for _ in range(ns):
        r.u16(); r.s(); r.u16(); r.u8(); r.u8(); r.u8(); r.u8(); r.u8(); r.u8()
        for _ in range(4): r.s()
    print('db.bin OK: actors=%d classes=%d skills=%d items=%d enemies=%d troops=%d states=%d left=%d' %
          (na, nc, nsk, ni, ne_, nt_, ns, r.left()))

def check_map(mid):
    p = os.path.join(DATA, 'map', 'map%03d.bin' % mid)
    b = open(p, 'rb').read()
    assert b[:5] == b'OKMAP'
    r = R(b); r.p = 5
    w, h = r.u16(), r.u16()
    scroll = r.u8()
    name = r.s()
    r.s()  # parallax
    r.u8(); r.i16(); r.i16(); r.u8(); r.u8()
    r.s(); r.u8(); r.u16(); r.i8()  # bgm
    r.s(); r.u8(); r.u16(); r.i8()  # bgs
    r.u32()
    ne = r.u32()
    for _ in range(ne):
        r.u16(); r.u16()
        for _ in range(3): r.u8()
    na = r.u16()
    atlas = []
    for _ in range(na):
        atlas.append(r.s())
    cells = w * h
    lower = [0] * (cells * 4)
    upper = [0] * (cells * 4)
    for i in range(cells):
        for f in range(4):
            lower[i * 4 + f] = r.u16()
        for f in range(4):
            upper[i * 4 + f] = r.u16()
        r.u8(); r.u8(); r.u8()
    nev = r.u16()
    for _ in range(nev):
        r.u16(); r.s(); r.u16(); r.u16()
        npg = r.u8()
        for _ in range(npg):
            r.s(); r.u8(); r.u16()
            r.u8(); r.u16(); r.u8(); r.u16(); r.u8(); r.u16(); r.u16(); r.u8()
            r.u8(); r.u16(); r.u8(); r.u16()
            r.u8(); r.u8(); r.u8(); r.u8(); r.u8(); r.u8(); r.u8(); r.u8(); r.u8()
            rn = r.u32()
            for _ in range(rn):
                r.u16()
                npr = r.u8()
                for _ in range(npr): r.param()
            r.u8(); r.u8(); r.u8()
            r.u8()
            nl = r.u32()
            for _ in range(nl):
                r.u16(); r.u8()
                npr = r.u8()
                for _ in range(npr): r.param()
    nonempty = sum(1 for c in lower if c)
    maxcell = max(lower) if lower else 0
    print('map%03d: %dx%d %s atlas=%d events=%d lower_cells=%d max_cell=%d left=%d' %
          (mid, w, h, name, na, nev, nonempty, maxcell, r.left()))
    return w, h

if __name__ == '__main__':
    check_sys()
    check_db()
    big = 0
    import glob
    for p in sorted(glob.glob(os.path.join(DATA, 'map', 'map*.bin'))):
        mid = int(os.path.basename(p)[3:6])
        w, h = check_map(mid)
        big = max(big, w * h)
    print('largest map cells:', big)
