# -*- coding: utf-8 -*-
"""Compile RPG Maker MV JSON data + bake per-map tile atlases for the PSP port.

Outputs to psp/data/:
  sys.bin, db.bin, common.bin, map/map%03d.bin, tex/atlas_*.tex, imgidx additions
"""
import json, os, struct, sys, hashlib, math
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import WWW, WORK, DATA

TEX = os.path.join(DATA, 'tex')
MAPD = os.path.join(DATA, 'map')
OUTIDX = os.path.join(DATA, 'imgidx.bin')

SCALE = 2.0 / 3.0          # 48 -> 32 px
T = 32                      # tile size in PSP space
HT = 16                     # half tile

# ---------------------------------------------------------------- serializers
class W:
    def __init__(self):
        self.b = bytearray()
    def u8(self, v): self.b += struct.pack('<B', v & 0xff)
    def u16(self, v): self.b += struct.pack('<H', v & 0xffff)
    def u32(self, v): self.b += struct.pack('<I', v & 0xffffffff)
    def i8(self, v): self.b += struct.pack('<b', v)
    def i16(self, v): self.b += struct.pack('<h', v)
    def i32(self, v): self.b += struct.pack('<i', v)
    def f32(self, v): self.b += struct.pack('<f', v)
    def raw(self, v): self.b += v
    def str(self, s):
        if s is None: s = ''
        e = s.encode('utf-8')
        self.u32(len(e)); self.b += e
    def tag(self, t): self.b += bytes([t])
    def param(self, p):
        """Generic event-command parameter."""
        if isinstance(p, bool):
            self.tag(2); self.u8(1 if p else 0)
        elif isinstance(p, int):
            # Negative command parameters (e.g. 205 route target -1 = player,
            # 213 target -1) cannot go through varint (it clamps <0 to 0).
            # Store them as float: param_int() casts float back to int.
            if p < 0:
                self.tag(1); self.f32(float(p))
            else:
                self.tag(0); self.varint(p)
        elif isinstance(p, float):
            self.tag(1); self.f32(p)
        elif isinstance(p, str):
            self.tag(3); self.str(p)
        elif isinstance(p, (list, tuple)):
            self.tag(4); self.u32(len(p))
            for x in p: self.param(x)
        elif isinstance(p, dict):
            self.tag(6); self.u32(len(p))
            for k, v in p.items():
                self.str(str(k))
                self.param(v)
        elif p is None:
            self.tag(5)
        else:
            raise TypeError('param type %r' % type(p))
    def varint(self, v):
        if v < 0: v = 0
        while True:
            b7 = v & 0x7f; v >>= 7
            if v: self.b += bytes([b7 | 0x80])
            else: self.b += bytes([b7]); break

# ------------------------------------------------------------------ autotile
FLOOR = [
    [[2,4],[1,4],[2,3],[1,3]],[[2,0],[1,4],[2,3],[1,3]],
    [[2,4],[3,0],[2,3],[1,3]],[[2,0],[3,0],[2,3],[1,3]],
    [[2,4],[1,4],[2,3],[3,1]],[[2,0],[1,4],[2,3],[3,1]],
    [[2,4],[3,0],[2,3],[3,1]],[[2,0],[3,0],[2,3],[3,1]],
    [[2,4],[1,4],[2,1],[1,3]],[[2,0],[1,4],[2,1],[1,3]],
    [[2,4],[3,0],[2,1],[1,3]],[[2,0],[3,0],[2,1],[1,3]],
    [[2,4],[1,4],[2,1],[3,1]],[[2,0],[1,4],[2,1],[3,1]],
    [[2,4],[3,0],[2,1],[3,1]],[[2,0],[3,0],[2,1],[3,1]],
    [[0,4],[1,4],[0,3],[1,3]],[[0,4],[3,0],[0,3],[1,3]],
    [[0,4],[1,4],[0,3],[3,1]],[[0,4],[3,0],[0,3],[3,1]],
    [[2,2],[1,2],[2,3],[1,3]],[[2,2],[1,2],[2,3],[3,1]],
    [[2,2],[1,2],[2,1],[1,3]],[[2,2],[1,2],[2,1],[3,1]],
    [[2,4],[3,4],[2,3],[3,3]],[[2,4],[3,4],[2,1],[3,3]],
    [[2,0],[3,4],[2,3],[3,3]],[[2,0],[3,4],[2,1],[3,3]],
    [[2,4],[1,4],[2,5],[1,5]],[[2,0],[1,4],[2,5],[1,5]],
    [[2,4],[3,0],[2,5],[1,5]],[[2,0],[3,0],[2,5],[1,5]],
    [[0,4],[3,4],[0,3],[3,3]],[[2,2],[1,2],[2,5],[1,5]],
    [[0,2],[1,2],[0,3],[1,3]],[[0,2],[1,2],[0,3],[3,1]],
    [[2,2],[3,2],[2,3],[3,3]],[[2,2],[3,2],[2,1],[3,3]],
    [[2,4],[3,4],[2,5],[3,5]],[[2,0],[3,4],[2,5],[3,5]],
    [[0,4],[1,4],[0,5],[1,5]],[[0,4],[3,0],[0,5],[1,5]],
    [[0,2],[3,2],[0,3],[3,3]],[[0,2],[1,2],[0,5],[1,5]],
    [[0,4],[3,4],[0,5],[3,5]],[[2,2],[3,2],[2,5],[3,5]],
    [[0,2],[3,2],[0,5],[3,5]],[[0,0],[1,0],[0,1],[1,1]]
]
WALL = [
    [[2,2],[1,2],[2,1],[1,1]],[[0,2],[1,2],[0,1],[1,1]],
    [[2,0],[1,0],[2,1],[1,1]],[[0,0],[1,0],[0,1],[1,1]],
    [[2,2],[3,2],[2,1],[3,1]],[[0,2],[3,2],[0,1],[3,1]],
    [[2,0],[3,0],[2,1],[3,1]],[[0,0],[3,0],[0,1],[3,1]],
    [[2,2],[1,2],[2,3],[1,3]],[[0,2],[1,2],[0,3],[1,3]],
    [[2,0],[1,0],[2,3],[1,3]],[[0,0],[1,0],[0,3],[1,3]],
    [[2,2],[3,2],[2,3],[3,3]],[[0,2],[3,2],[0,3],[3,3]],
    [[2,0],[3,0],[2,3],[3,3]],[[0,0],[3,0],[0,3],[3,3]]
]
WATERFALL = [
    [[2,0],[1,0],[2,1],[1,1]],[[0,0],[1,0],[0,1],[1,1]],
    [[2,0],[3,0],[2,1],[3,1]],[[0,0],[3,0],[0,1],[3,1]]
]

def is_a1(t): return 2048 <= t < 2816
def is_a2(t): return 2816 <= t < 4352
def is_a3(t): return 4352 <= t < 5888
def is_a4(t): return 5888 <= t < 8192
def is_a5(t): return 1536 <= t < 2048
def kind_of(t): return (t - 2048) // 48
def shape_of(t): return (t - 2048) % 48

class TileBaker:
    """Bakes MV tiles (at 32px scale) into 32x32 RGBA cells."""
    def __init__(self, tileset_names, flags):
        self.sheets = {}
        self.cache = {}
        self.flags = flags
        for i, name in enumerate(tileset_names):
            if not name:
                continue
            p = os.path.join(WORK, 'img', 'tilesets', name + '.png')
            if not os.path.exists(p):
                # maybe plain png in www
                p = os.path.join(WWW, 'img', 'tilesets', name + '.png')
            if os.path.exists(p):
                img = Image.open(p).convert('RGBA')
                nw = max(16, int(round(img.width * SCALE)))
                nh = max(16, int(round(img.height * SCALE)))
                self.sheets[i] = img.resize((nw, nh), Image.LANCZOS)
        self.cell_cache = {}

    def has_sheet(self, i):
        return i in self.sheets

    def blit_quarter(self, cell, src_img, sx, sy, dx, dy, w, h):
        crop = src_img.crop((sx, sy, sx + w, sy + h))
        cell.paste(crop, (dx, dy))

    def cell_for(self, tile_id, frame=0):
        key = (tile_id, frame)
        if key in self.cell_cache:
            return self.cell_cache[key]
        cell = Image.new('RGBA', (T, T), (0, 0, 0, 0))
        if tile_id <= 0 or tile_id >= 8192:
            self.cell_cache[key] = cell
            return cell
        if is_a1(tile_id):
            self.draw_a1(cell, tile_id, frame)
        elif is_a2(tile_id):
            self.draw_a2(cell, tile_id)
        elif is_a3(tile_id):
            self.draw_a3(cell, tile_id)
        elif is_a4(tile_id):
            self.draw_a4(cell, tile_id)
        else:
            self.draw_normal(cell, tile_id)
        self.cell_cache[key] = cell
        return cell

    def draw_normal(self, cell, tile_id):
        set_num = 4 if is_a5(tile_id) else 5 + tile_id // 256
        src = self.sheets.get(set_num)
        if not src:
            return
        sx = ((tile_id // 128) % 2 * 8 + tile_id % 8) * T
        sy = ((tile_id % 256 // 8) % 16) * T
        self.blit_quarter(cell, src, sx, sy, 0, 0, T, T)

    def draw_a1(self, cell, tile_id, frame):
        table = FLOOR
        kind = kind_of(tile_id)
        shape = shape_of(tile_id)
        tx, ty = kind % 8, kind // 8
        bx = by = 0
        set_num = 0
        wsi = [0, 1, 2, 1][frame % 4]
        if kind == 0:
            bx, by = wsi * 2, 0
        elif kind == 1:
            bx, by = wsi * 2, 3
        elif kind == 2:
            bx, by = 6, 0
        elif kind == 3:
            bx, by = 6, 3
        else:
            bx = tx // 4 * 8
            by = ty * 6 + (tx // 2) % 2 * 3
            if kind % 2 == 0:
                bx += wsi * 2
            else:
                bx += 6
                table = WATERFALL
                by += frame % 3
        self.draw_autotile(cell, tile_id, set_num, bx, by, table)

    def draw_a2(self, cell, tile_id):
        kind = kind_of(tile_id)
        tx, ty = kind % 8, kind // 8
        self.draw_autotile(cell, tile_id, 1, tx * 2, (ty - 2) * 3, FLOOR, is_table=(self.flags[tile_id] & 0x80) != 0)

    def draw_a3(self, cell, tile_id):
        kind = kind_of(tile_id)
        tx, ty = kind % 8, kind // 8
        self.draw_autotile(cell, tile_id, 2, tx * 2, (ty - 6) * 2, WALL)

    def draw_a4(self, cell, tile_id):
        kind = kind_of(tile_id)
        tx, ty = kind % 8, kind // 8
        by = math.floor((ty - 10) * 2.5 + (0.5 if ty % 2 == 1 else 0))
        table = WALL if ty % 2 == 1 else FLOOR
        self.draw_autotile(cell, tile_id, 3, tx * 2, by, table)

    def draw_autotile(self, cell, tile_id, set_num, bx, by, table, is_table=False):
        src = self.sheets.get(set_num)
        if not src:
            return
        shape = shape_of(tile_id)
        t = table[shape] if shape < len(table) else None
        if not t:
            return
        for i in range(4):
            qsx, qsy = t[i][0], t[i][1]
            sx1 = (bx * 2 + qsx) * HT
            sy1 = (by * 2 + qsy) * HT
            dx1 = (i % 2) * HT
            dy1 = (i // 2) * HT
            if is_table and (qsy == 1 or qsy == 5):
                qsx2, qsy2 = qsx, 3
                if qsy == 1:
                    qsx2 = [0, 3, 2, 1][qsx]
                sx2 = (bx * 2 + qsx2) * HT
                sy2 = (by * 2 + qsy2) * HT
                self.blit_quarter(cell, src, sx2, sy2, dx1, dy1, HT, HT)
                dy1 += HT // 2
                self.blit_quarter(cell, src, sx1, sy1 + HT // 2, dx1, dy1, HT, HT // 2)
            else:
                self.blit_quarter(cell, src, sx1, sy1, dx1, dy1, HT, HT)

    def draw_table_edge(self, cell, tile_id):
        """Table edge (from A2 table tile above) drawn on top half of cell."""
        if not is_a2(tile_id):
            return
        kind = kind_of(tile_id)
        shape = shape_of(tile_id)
        tx, ty = kind % 8, kind // 8
        src = self.sheets.get(1)
        if not src:
            return
        t = FLOOR[shape] if shape < len(FLOOR) else None
        if not t:
            return
        bx, by = tx * 2, (ty - 2) * 3
        for i in range(2):
            qsx, qsy = t[2 + i][0], t[2 + i][1]
            sx1 = (bx * 2 + qsx) * HT
            sy1 = (by * 2 + qsy) * HT + HT // 2
            dx1 = (i % 2) * HT
            dy1 = (i // 2) * HT
            self.blit_quarter(cell, src, sx1, sy1, dx1, dy1, HT, HT // 2)

    def draw_shadow(self, cell, bits):
        if not (bits & 0x0f):
            return
        sh = Image.new('RGBA', (HT, HT), (0, 0, 0, 128))
        for i in range(4):
            if bits & (1 << i):
                cell.paste(sh, ((i % 2) * HT, (i // 2) * HT), sh)

# ------------------------------------------------------------------ atlas
class Atlas:
    def __init__(self):
        self.cells = {}   # hash -> (img, idx)
        self.imgs = []

    def add(self, img):
        h = hashlib.md5(img.tobytes()).digest()
        if h in self.cells:
            return self.cells[h][1]
        idx = len(self.imgs)
        self.cells[h] = (img, idx)
        self.imgs.append(img)
        return idx

def pow2(v):
    p = 1
    while p < v: p <<= 1
    return p

def save_atlas_pages(imgs, prefix, index_add):
    """Pack cell images into 512x512 pages, write .tex T8, append to imgidx."""
    pages = []
    page = Image.new('RGBA', (512, 512), (0, 0, 0, 0))
    slot = 0
    for img in imgs:
        if slot >= 256:
            pages.append(page)
            page = Image.new('RGBA', (512, 512), (0, 0, 0, 0))
            slot = 0
        page.paste(img, ((slot % 16) * T, (slot // 16) * T))
        slot += 1
    if slot:
        pages.append(page)
    from convert_tex import quantize_t8, write_tex  # reuse
    entries = []
    for pi, pg in enumerate(pages):
        fname = '%s_%d.tex' % (prefix, pi)
        write_tex(os.path.join(TEX, fname), pg, 0, 0, 256, 256)
        entries.append(fname)
    return entries

# ------------------------------------------------------------------ main
def load_json(name):
    p = os.path.join(WWW, 'data', name)
    with open(p, 'rb') as f:
        return json.load(f)

def serialize_list(w, lst):
    w.u32(len(lst))
    for c in lst:
        w.u16(c.get('code', 0))
        w.u8(c.get('indent', 0))
        params = c.get('parameters', [])
        w.u8(len(params))
        for p in params:
            w.param(p)

def serialize_move_route(w, mr):
    if not mr:
        w.u32(0)
        return
    lst = mr.get('list', [])
    w.u32(len(lst))
    for c in lst:
        w.u16(c.get('code', 0))
        params = c.get('parameters', [])
        w.u8(len(params))
        for p in params:
            w.param(p)
    w.u8(1 if mr.get('repeat') else 0)
    w.u8(1 if mr.get('skippable') else 0)
    w.u8(1 if mr.get('wait') else 0)

def compile_map(m, map_id, tilesets, infos_name):
    w = W()
    w.raw(b'OKMAP')
    w.u16(m['width']); w.u16(m['height'])
    w.u8(m.get('scrollType', 0))
    w.str(infos_name)
    pn = m.get('parallaxName') or ''
    w.str(pn)
    w.u8(1 if m.get('parallaxShow') else 0)
    w.i16(int(m.get('parallaxSx', 0))); w.i16(int(m.get('parallaxSy', 0)))
    w.u8(1 if m.get('parallaxLoopX') else 0); w.u8(1 if m.get('parallaxLoopY') else 0)
    for key in ('bgm', 'bgs'):
        d = m.get(key) or {}
        w.str(d.get('name') or ''); w.u8(d.get('volume', 90)); w.u16(d.get('pitch', 100)); w.i8(d.get('pan', 0))
    # encounters
    enc = m.get('encounterList') or []
    w.u32(m.get('encounterStep', 30))
    w.u32(len(enc))
    for e in enc:
        w.u16(e.get('troopId', 0)); w.u16(e.get('weight', 5))
        rs = e.get('regionSet') or [0, 0, 0]
        for i in range(3):
            w.u8(rs[i] if i < len(rs) else 0)
    ts = tilesets[m.get('tilesetId', 1)]
    names = ts['tilesetNames']
    flags = ts['flags']
    if len(flags) < 8192:
        flags = flags + [0] * (8192 - len(flags))
    baker = TileBaker(names, flags)
    w_, h_ = m['width'], m['height']
    data = m['data']
    L = w_ * h_
    layers = [data[z * L:(z + 1) * L] for z in range(6)]
    atlas = Atlas()
    # reserve cell 0 as the empty cell (runtime treats 0 as "no tile")
    atlas.add(Image.new('RGBA', (T, T), (0, 0, 0, 0)))
    lower_cells = []   # per cell: [4 variant cell indexes]
    upper_cells = []   # per cell: [4 variant cell indexes]
    regions = []
    passbits = []
    special = []
    # frame variant counts per tile id
    def variant_count(t):
        if is_a1(t):
            k = kind_of(t)
            if k < 4 or k % 2 == 0:
                return 4
            return 3
        return 1
    for y in range(h_):
        for x in range(w_):
            i = y * w_ + x
            g = layers[0][i]; b1 = layers[1][i]; c2 = layers[2][i]; d3 = layers[3][i]
            sh = layers[4][i] & 0x0f
            reg = layers[5][i] & 0xff
            regions.append(reg)
            # lower composite: ground (+B if not higher) + shadow + table edge
            lv = [0, 0, 0, 0]
            uv = [0, 0, 0, 0]
            vc = variant_count(g)
            for f in range(4):
                cell = Image.new('RGBA', (T, T), (0, 0, 0, 0))
                gt = baker.cell_for(g, f if f < vc else f % vc)
                cell.paste(gt, (0, 0))
                if b1 and not (flags[b1] & 0x10):
                    cell.alpha_composite(baker.cell_for(b1))
                if sh:
                    baker.draw_shadow(cell, sh)
                # table edge from B tile above
                if y > 0:
                    up_b = layers[1][(y - 1) * w_ + x]
                    if (up_b and is_a2(up_b) and (flags[up_b] & 0x80)
                            and not (b1 and is_a2(b1) and (flags[b1] & 0x80))
                            and not (is_a3(g) or is_a4(g))):
                        baker.draw_table_edge(cell, up_b)
                # MV's lower tile list is [layer0, layer1, shadow, table edge,
                # layer2, layer3].  Only tiles with the ☆ (higher) flag move to
                # the upper pass.  Previously non-☆ C/D tiles were dropped by
                # the baker completely, which erased whole trees/buildings from
                # the visible scene (the 'scene textures corrupted' bug).
                if c2 and not (flags[c2] & 0x10):
                    cell.alpha_composite(baker.cell_for(c2))
                if d3 and not (flags[d3] & 0x10):
                    cell.alpha_composite(baker.cell_for(d3))
                lv[f] = atlas.add(cell)
            # upper composite: B/C/D higher tiles
            up_tiles = [t for t in (b1, c2, d3) if t and (flags[t] & 0x10)]
            if up_tiles:
                vc = max(variant_count(t) for t in up_tiles) if any(is_a1(t) for t in up_tiles) else 1
                vc = max(1, vc)
                for f in range(4):
                    cell = Image.new('RGBA', (T, T), (0, 0, 0, 0))
                    for t in up_tiles:
                        n = variant_count(t)
                        cell.alpha_composite(baker.cell_for(t, f % n if n > 1 else 0))
                    uv[f] = atlas.add(cell)
            lower_cells.append(lv)
            upper_cells.append(uv)
            # passability per direction (d: 0=down? MV: d 2 down,4 left,6 right,8 up -> bit 1<<(d/2-1))
            pb = 0
            for di, d in enumerate((2, 4, 6, 8)):
                bit = 1 << (d // 2 - 1)
                ok = True
                for t in (d3, c2, b1, g):
                    fl = flags[t] if t < 8192 else 0
                    if fl & 0x10:
                        continue
                    if (fl & bit) == 0:
                        ok = True
                        break
                    if (fl & bit) == bit:
                        ok = False
                        break
                else:
                    ok = False
                if ok:
                    pb |= 1 << di
            # TMMoveEx parameters: passableRegionId=255, dontPassRegionId=247.
            # Region 254 is only in YEP_SmartJump's illegal jump-destination list;
            # it does NOT block walking in the original game (it marks doors).
            if reg == 255:
                pb = 0x0f
            elif reg == 247:
                pb = 0
            passbits.append(pb)
            sp = 0
            for t in (d3, c2, b1):
                fl = flags[t] if t < 8192 else 0
                if fl & 0x20: sp |= 0x01
                if fl & 0x40: sp |= 0x02
                if fl & 0x80: sp |= 0x04
                if fl & 0x100: sp |= 0x08
            special.append(sp)
    # atlas pages
    page_names = save_atlas_pages(atlas.imgs, 'atlas_m%03d' % map_id, None)
    w.u16(len(page_names))
    for pn_ in page_names:
        w.str(pn_)
    for i in range(L):
        for f in range(4):
            v = lower_cells[i][f]
            w.u16(v)
        for f in range(4):
            v = upper_cells[i][f]
            w.u16(v)
        w.u8(passbits[i]); w.u8(special[i]); w.u8(regions[i])
    # events
    evs = [e for e in m.get('events') or [] if e]
    w.u16(len(evs))
    for e in evs:
        w.u16(e.get('id', 0))
        w.str(e.get('name') or '')
        w.u16(e.get('x', 0)); w.u16(e.get('y', 0))
        pages = [p for p in (e.get('pages') or []) if p]
        w.u8(len(pages))
        for p in pages:
            img = p.get('image') or {}
            w.str(img.get('characterName') or '')
            w.u8(img.get('characterIndex', 0) & 0xff)
            w.u16(img.get('tileId', 0) or 0)
            cond = p.get('conditions') or {}
            w.u8(1 if cond.get('switch1Valid') else 0); w.u16(cond.get('switch1Id', 0) or 0)
            w.u8(1 if cond.get('switch2Valid') else 0); w.u16(cond.get('switch2Id', 0) or 0)
            w.u8(1 if cond.get('variableValid') else 0); w.u16(cond.get('variableId', 0) or 0); w.u16(cond.get('variableValue', 0) or 0)
            ss = (cond.get('selfSwitchCh') or '') if cond.get('selfSwitchValid') else ''
            w.u8({'A': 1, 'B': 2, 'C': 3, 'D': 4}.get(ss, 0))
            w.u8(1 if cond.get('itemValid') else 0); w.u16(cond.get('itemId', 0) or 0)
            w.u8(1 if cond.get('actorValid') else 0); w.u16(cond.get('actorId', 0) or 0)
            w.u8(p.get('trigger', 0)); w.u8(1 if p.get('directionFix') else 0)
            w.u8(1 if p.get('through') else 0); w.u8(p.get('moveType', 0))
            w.u8(p.get('moveSpeed', 3)); w.u8(p.get('moveFrequency', 3))
            w.u8(p.get('priorityType', 1)); w.u8(1 if p.get('stepAnime') else 0)
            w.u8(1 if p.get('walkAnime') else 0)
            serialize_move_route(w, p.get('moveRoute'))
            # event tile passability
            pb2 = 0
            tid = img.get('tileId', 0) or 0
            if tid:
                for di, d in enumerate((2, 4, 6, 8)):
                    bit = 1 << (d // 2 - 1)
                    fl = flags[tid] if tid < 8192 else 0
                    if (fl & bit) == 0:
                        pb2 |= 1 << di
            w.u8(pb2)
            lst = p.get('list') or []
            serialize_list(w, lst)
    return w.b

def compile_sys(sysj, mapinfos):
    w = W()
    w.raw(b'OKSYS')
    w.str(sysj.get('gameTitle') or '')
    w.str(sysj.get('currencyUnit') or '')
    w.u16(sysj.get('startMapId', 1)); w.u16(sysj.get('startX', 0)); w.u16(sysj.get('startY', 0))
    # max switch/var from map events
    max_sw = max(0, len(sysj.get('switches') or []) - 1)
    max_var = max(0, len(sysj.get('variables') or []) - 1)
    w.u16(max_sw); w.u16(max_var)
    w.str(sysj.get('title1Name') or '')
    tb = sysj.get('titleBgm') or {}
    w.str(tb.get('name') or ''); w.i8(tb.get('pan', 0)); w.u16(tb.get('pitch', 100)); w.u8(tb.get('volume', 90))
    sounds = sysj.get('sounds') or []
    for i in range(24):
        s = sounds[i] if i < len(sounds) else {}
        w.str(s.get('name') or ''); w.i8(s.get('pan', 0)); w.u16(s.get('pitch', 100)); w.u8(s.get('volume', 90))
    for key in ('elements',):
        arr = sysj.get(key) or []
        for i in range(10):
            w.str(arr[i] if i < len(arr) else '')
    terms = sysj.get('terms') or {}
    for key in ('basic', 'params'):
        arr = terms.get(key) or []
        for i in range(10):
            w.str(arr[i] if i < len(arr) else '')
    cmds = terms.get('commands') or []
    for i in range(30):
        w.str(cmds[i] if i < len(cmds) else '')
    msgs = terms.get('messages') or {}
    w.u16(len(msgs))
    for k, v in msgs.items():
        w.str(k); w.str(v)
    mc = sysj.get('menuCommands') or [True] * 6
    for i in range(6):
        w.u8(1 if (mc[i] if i < len(mc) else True) else 0)
    tone = sysj.get('windowTone') or [0, 0, 0, 0]
    for i in range(4):
        w.i8(tone[i])
    w.str(sysj.get('battleback1Name') or ''); w.str(sysj.get('battleback2Name') or '')
    # party start members
    pm = sysj.get('partyMembers') or [1]
    w.u8(len(pm))
    for m_ in pm:
        w.u16(m_)
    return w.b

def level_table(curve, max_level=99):
    """MV param curve: array of 99 values (index0=level1)? Verify: MV params[i] length 100."""
    out = []
    for lv in range(1, max_level + 1):
        idx = lv - 1
        v = curve[idx] if idx < len(curve) else (curve[-1] if curve else 1)
        out.append(int(v))
    return out

def compile_db():
    actors = load_json('Actors.json')
    classes = load_json('Classes.json')
    skills = load_json('Skills.json')
    items = load_json('Items.json')
    weapons = load_json('Weapons.json')
    armors = load_json('Armors.json')
    enemies = load_json('Enemies.json')
    troops = load_json('Troops.json')
    states = load_json('States.json')
    w = W()
    w.raw(b'OKDB ')
    def sarr(arr):
        w.u16(len(arr) - 1 if arr and arr[0] is None else len(arr))
        for a in arr:
            if a is None:
                continue
            yield a
    # actors
    act = [a for a in actors if a]
    w.u16(len(act))
    for a in act:
        w.u16(a['id']); w.str(a['name']); w.str(a['nickname'])
        w.u16(a['classId']); w.u16(a.get('initialLevel', 1)); w.u16(a.get('maxLevel', 99))
        for i in range(5):
            w.u16((a.get('equips') or [])[i] if i < len(a.get('equips') or []) else 0)
        w.str(a.get('characterName') or ''); w.u8(a.get('characterIndex', 0))
        w.str(a.get('faceName') or ''); w.u8(a.get('faceIndex', 0))
        w.str(a.get('profile') or '')
    # classes
    cls = [c for c in classes if c]
    w.u16(len(cls))
    for c in cls:
        w.u16(c['id']); w.str(c['name'])
        for pi in range(8):
            curve = c['params'][pi] if pi < len(c['params']) else [1] * 100
            tab = level_table(curve)
            for v in tab:
                w.u16(v)
        ls = c.get('learnings') or []
        w.u16(len(ls))
        for lrn in ls:
            w.u16(lrn.get('level', 1)); w.u16(lrn.get('skillId', 0))
        ep = c.get('expParams') or [30, 20, 30, 30]
        for i in range(4):
            w.u16(ep[i])
    # skills
    sk = [s for s in skills if s]
    w.u16(len(sk))
    for s in sk:
        w.u16(s['id']); w.str(s['name']); w.u16(s.get('iconIndex', 0)); w.str(s.get('description') or '')
        w.u16(s.get('mpCost', 0)); w.u16(s.get('tpCost', 0)); w.u8(s.get('scope', 1)); w.u8(s.get('stypeId', 1))
        dmg = s.get('damage') or {}
        w.u8(dmg.get('type', 0)); w.u8(dmg.get('elementId', 0)); w.str(dmg.get('formula') or '0')
        w.u8(dmg.get('variance', 20)); w.u8(1 if dmg.get('critical') else 0)
        fx = s.get('effects') or []
        w.u16(len(fx))
        for f in fx:
            w.u16(f.get('code', 0)); w.u16(f.get('dataId', 0)); w.f32(f.get('value1', 0) or 0); w.f32(f.get('value2', 0) or 0)
    # items
    it = [x for x in items if x]
    w.u16(len(it))
    for s in it:
        w.u16(s['id']); w.str(s['name']); w.u16(s.get('iconIndex', 0)); w.str(s.get('description') or '')
        w.u32(s.get('price', 0)); w.u8(1 if s.get('consumable') else 0); w.u8(s.get('occasion', 0)); w.u8(s.get('scope', 0))
        w.u8(s.get('itypeId', 0))
        dmg = s.get('damage') or {}
        w.u8(dmg.get('type', 0)); w.u8(dmg.get('elementId', 0)); w.str(dmg.get('formula') or '0')
        w.u8(dmg.get('variance', 20)); w.u8(1 if dmg.get('critical') else 0)
        fx = s.get('effects') or []
        w.u16(len(fx))
        for f in fx:
            w.u16(f.get('code', 0)); w.u16(f.get('dataId', 0)); w.f32(f.get('value1', 0) or 0); w.f32(f.get('value2', 0) or 0)
    # weapons / armors
    for arr, kind in ((weapons, 0), (armors, 1)):
        lst = [x for x in arr if x]
        w.u16(len(lst))
        for s in lst:
            w.u16(s['id']); w.str(s['name']); w.u16(s.get('iconIndex', 0)); w.str(s.get('description') or '')
            w.u32(s.get('price', 0)); w.u16(s.get('etypeId', 0))
            for pi in range(8):
                w.i16(s.get('params', [0] * 8)[pi])
            tr = s.get('traits') or []
            w.u16(len(tr))
            for t in tr:
                w.u16(t.get('code', 0)); w.u16(t.get('dataId', 0)); w.f32(t.get('value', 0) or 0)
    # enemies
    en = [x for x in enemies if x]
    w.u16(len(en))
    for e in en:
        w.u16(e['id']); w.str(e['name']); w.str(e.get('battlerName') or ''); w.u8(e.get('battlerHue', 0))
        for pi in range(8):
            w.u32(e['params'][pi])
        w.u32(e.get('exp', 0)); w.u32(e.get('gold', 0))
        drops = e.get('dropItems') or []
        w.u8(len(drops))
        for d in drops:
            w.u8(d.get('kind', 0)); w.u16(d.get('dataId', 1)); w.u8(d.get('denominator', 1))
        acts = e.get('actions') or []
        w.u8(len(acts))
        for a_ in acts:
            w.u16(a_.get('skillId', 1)); w.u8(a_.get('rating', 5))
            w.u8(a_.get('conditionType', 0)); w.f32(a_.get('conditionParam1', 0) or 0); w.f32(a_.get('conditionParam2', 0) or 0)
    # troops
    tr_ = [x for x in troops if x]
    w.u16(len(tr_))
    for t in tr_:
        w.u16(t['id']); w.str(t['name'])
        mem = t.get('members') or []
        w.u8(len(mem))
        for mm in mem:
            w.u16(mm.get('enemyId', 1)); w.u16(mm.get('x', 0)); w.u16(mm.get('y', 0)); w.u8(1 if mm.get('hidden') else 0)
        pages = t.get('pages') or []
        w.u8(len(pages))
        for p in pages:
            cnd = p.get('conditions') or {}
            w.u8(1 if cnd.get('turnEnd') else 0)
            w.u8(1 if cnd.get('turnValid') else 0); w.u16(cnd.get('turnA', 0) or 0); w.u16(cnd.get('turnB', 0) or 0)
            w.u8(1 if cnd.get('enemyValid') else 0); w.u16(cnd.get('enemyIndex', 0) or 0); w.u8(cnd.get('enemyHp', 0) or 0)
            w.u8(1 if cnd.get('actorValid') else 0); w.u16(cnd.get('actorId', 0) or 0); w.u8(cnd.get('actorHp', 0) or 0)
            w.u8(1 if cnd.get('switchValid') else 0); w.u16(cnd.get('switchId', 0) or 0)
            w.u8(p.get('span', 0))
            serialize_list(w, p.get('list') or [])
    # states
    st = [x for x in states if x]
    w.u16(len(st))
    for s in st:
        w.u16(s['id']); w.str(s['name']); w.u16(s.get('iconIndex', 0))
        w.u8(s.get('restriction', 0)); w.u8(s.get('priority', 50))
        w.u8(s.get('removalTiming', 0)); w.u8(s.get('autoRemovalTiming', 0)); w.u8(s.get('minTurns', 1)); w.u8(s.get('maxTurns', 1))
        for i in range(4):
            w.str(s.get('message%d' % (i + 1)) or '')
    return w.b

def compile_common():
    ce = load_json('CommonEvents.json')
    w = W()
    w.raw(b'OKCOM')
    lst = [c for c in ce if c]
    w.u16(len(lst))
    for c in lst:
        w.u16(c['id']); w.str(c['name']); w.u8(c.get('trigger', 0)); w.u16(c.get('switchId', 0))
        serialize_list(w, c.get('list') or [])
    return w.b

def main():
    os.makedirs(MAPD, exist_ok=True)
    os.makedirs(TEX, exist_ok=True)
    sysj = load_json('System.json')
    tilesets = load_json('Tilesets.json')
    mapinfos = load_json('MapInfos.json')
    # sys.bin
    with open(os.path.join(DATA, 'sys.bin'), 'wb') as f:
        f.write(bytes(compile_sys(sysj, mapinfos)))
    print('sys.bin ok')
    with open(os.path.join(DATA, 'db.bin'), 'wb') as f:
        f.write(bytes(compile_db()))
    print('db.bin ok')
    with open(os.path.join(DATA, 'common.bin'), 'wb') as f:
        f.write(bytes(compile_common()))
    print('common.bin ok')
    # maps
    import glob, re
    count = 0
    for p in sorted(glob.glob(os.path.join(WWW, 'data', 'Map*.json'))):
        base = os.path.basename(p)
        mth = re.match(r'Map(\d+)\.json', base)
        if not mth:
            continue
        mid = int(mth.group(1))
        m = load_json('Map%03d.json' % mid)
        # MapNameExtend.js shows Game_Map.displayName(), which is
        # $dataMap.displayName (the MapNNN.json "displayName" field), not the
        # MapInfos editor name.  plugins.js has "実名表示": "false", so an
        # empty displayName must stay empty (no MapInfos fallback).  Using
        # MapInfos here displayed Japanese editor names such as
        # "家のある田園"/"鹿の湯旅館" instead of the game's "田园"/"鹿之汤旅馆".
        name = (m.get('displayName') or '').strip()
        out = compile_map(m, mid, tilesets, name)
        with open(os.path.join(MAPD, 'map%03d.bin' % mid), 'wb') as f:
            f.write(bytes(out))
        count += 1
        print('map%03d.bin ok (%d bytes, %dx%d)' % (mid, len(out), m['width'], m['height']))
    print('total maps:', count)

if __name__ == '__main__':
    main()
