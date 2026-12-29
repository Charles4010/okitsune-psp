# -*- coding: utf-8 -*-
"""Convert decrypted PNGs to PSP-friendly .tex textures (8-bit paletted).

.tex format (little-endian):
  magic  "OKTX"  (4)
  version u32 = 1
  fmt     u8   (0 = T8 paletted; 1 = RGBA4444; 2 = RGBA8888)
  flags   u8   (bit0 = piece)
  cell_w  u16, cell_h u16      (logical cell size in this texture)
  cols    u16, rows u16        (cells per piece)
  scale_x u16 (8.8 fixed, 256 = 1.0 extra scale already applied to this texture)
  scale_y u16
  w       u16, h u16           (pixel dims, power of two)
  reserved u16
  [palette: 256 * 4 bytes RGBA]  (only if fmt == 0)
  [pixels: w*h bytes]            (only if fmt == 0)

Categories:
  tilesets   : cell 48 -> 32 (scale 2/3), fit into 512x512, T8 quantized
  characters : cell 48 -> 32, split 12x8 sheet into 4 direction pieces (128x64)
  pictures   : arbitrary size; scale 2/3; if > 512, extra scale so it fits
  titles1/2  : like pictures
  parallaxes : like pictures (tile at 32px, 1/3? keep 2/3, no cells)
  animations : cell 192 -> 128; sheets 5 cols x N rows; split into 512x512 pieces
  enemies    : like pictures
  system     : like pictures (window skin 96->64, icons 32->?? keep 2/3)
  weather    : like pictures
"""
import json, os, struct, sys, math, re
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WWW = os.path.join(ROOT, 'www')
WORK = os.path.join(ROOT, 'psp', 'work')
OUTDIR = os.path.join(ROOT, 'psp', 'data', 'tex')
OUTIDX = os.path.join(ROOT, 'psp', 'data', 'imgidx.bin')

SCALE = 2.0 / 3.0          # MV 48px grid -> 32px
SCALE_FIX = int(SCALE * 256)  # 8.8 fixed

def pow2_up(v):
    p = 1
    while p < v:
        p <<= 1
    return p

def quantize_t8(img):
    """Quantize RGBA image to <=256 colors, transparent pixels alpha=0."""
    img = img.convert('RGBA')
    # force fully-transparent pixels to a single known color so quantization
    # doesn't waste palette entries on invisible colors
    px = img.load()
    w, h = img.size
    # find colors of opaque/semi pixels
    if img.getcolors(maxcolors=1000000) is not None:
        pass
    # simple quantize with transparency preserved via palette alpha
    q = img.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    pal = q.getpalette()  # 768 RGB bytes
    # rebuild RGBA palette: find transparent color
    # Pillow quantize loses alpha; re-derive alpha per palette entry by sampling
    pal_img = Image.new('P', (1, 1))
    pal_img.putpalette(pal)
    rgba_pal = []
    # map quantized indices
    qpx = q.load()
    alpha_map = {}
    for y in range(0, h, max(1, h // 64)):
        for x in range(0, w, max(1, w // 64)):
            a = px[x, y][3]
            i = qpx[x, y]
            alpha_map[i] = alpha_map.get(i, a)
    for i in range(256):
        r = pal[i * 3]; g = pal[i * 3 + 1]; b = pal[i * 3 + 2]
        a = alpha_map.get(i, 0)
        if a < 8:
            a = 0
            r = g = b = 0
        rgba_pal.append((r, g, b, a))
    return q, rgba_pal

def write_tex(path, img, cell_w=0, cell_h=0, scale_x=SCALE_FIX, scale_y=SCALE_FIX, fmt=2):
    img = img.convert('RGBA')
    w, h = img.size
    cols = rows = 0
    if cell_w:
        cols = w // cell_w
        rows = h // cell_h
    if fmt == 2:
        data = img.tobytes()
        pal = [(0,0,0,0)]*256
    else:
        q, pal = quantize_t8(img)
        data = q.tobytes()
    with open(path, 'wb') as f:
        f.write(b'OKTX')
        f.write(struct.pack('<I', 1))
        f.write(bytes([fmt, 0]))
        f.write(struct.pack('<HHHH', cell_w, cell_h, cols, rows))
        f.write(struct.pack('<HH', scale_x, scale_y))
        f.write(struct.pack('<HHH', w, h, 0))
        for r, g, b, a in pal:
            f.write(bytes([r, g, b, a]))
        f.write(data)
    return w, h, cols, rows

# category -> (subdir, mode)
CATS = {
    'tilesets': 'img/tilesets',
    'characters': 'img/characters',
    'pictures': 'img/pictures',
    'titles1': 'img/titles1',
    'titles2': 'img/titles2',
    'parallaxes': 'img/parallaxes',
    'animations': 'img/animations',
    'enemies': 'img/enemies',
    'system': 'img/system',
    'weather': 'img/weather',
    'sv_actors': 'img/sv_actors',
    'sv_enemies': 'img/sv_enemies',
    'charparticles': 'img/charparticles',
}

INDEX = {}   # logical name (cat + '/' + base) -> {'pieces': [(file, col0, row0)], 'cellw':, 'cellh':, 'mv_w':, 'mv_h':, 'scale': }
STATS = {}

def reg(idx_key, piece_file, col0, row0, cell_w, cell_h, mv_w, mv_h, sx, sy):
    e = INDEX.setdefault(idx_key, {
        'pieces': [], 'cellw': cell_w, 'cellh': cell_h,
        'mv_w': mv_w, 'mv_h': mv_h, 'sx': sx, 'sy': sy,
    })
    e['pieces'].append([piece_file, col0, row0])

def split_into_pieces(img, maxsz=512):
    w, h = img.size
    nw = math.ceil(w / maxsz); nh = math.ceil(h / maxsz)
    out = []
    for j in range(nh):
        for i in range(nw):
            box = (i * maxsz, j * maxsz, min((i + 1) * maxsz, w), min((j + 1) * maxsz, h))
            crop = img.crop(box)
            canvas = Image.new('RGBA', (pow2_up(crop.width), pow2_up(crop.height)), (0, 0, 0, 0))
            canvas.paste(crop, (0, 0))
            out.append((canvas, i, j))
    return out

def process_sheet(idx_key, src_path, cell_mv, cat):
    img = Image.open(src_path).convert('RGBA')
    mv_w, mv_h = img.size
    cell = int(round(cell_mv * SCALE))
    nw = pow2_up(int(round(mv_w * SCALE)))
    nh = pow2_up(int(round(mv_h * SCALE)))
    if nw > 512:
        nw = 512
    if nh > 512:
        nh = 512
    extra = nw * 256 // max(1, int(round(mv_w * SCALE)))  # 8.8 fixed extra scale
    img2 = img.resize((nw, nh), Image.LANCZOS if cat in ('tilesets',) else Image.NEAREST)
    sx = int(SCALE * extra / 256 * 256)  # == SCALE*256
    # split pieces if still >512 (shouldn't after clamp) 
    pieces = split_into_pieces(img2) if (img2.width > 512 or img2.height > 512) else [(img2, 0, 0)]
    for k, (pimg, ci, cj) in enumerate(pieces):
        fname = '%s_%d.tex' % (idx_key.replace('/', '_').replace('\\', '_'), k)
        w, h, cols, rows = write_tex(os.path.join(OUTDIR, fname), pimg, cell, cell, SCALE_FIX, SCALE_FIX)
        reg(idx_key, fname, ci, cj, cell, cell, mv_w, mv_h, SCALE_FIX, SCALE_FIX)

def process_parallax(idx_key, src_path, cat):
    """Parallax maps: full-size 2/3 scale, split into <=512 pieces (grid)."""
    img = Image.open(src_path).convert('RGBA')
    mv_w, mv_h = img.size
    nw = int(round(mv_w * SCALE))
    nh = int(round(mv_h * SCALE))
    if nw < 16: nw = 16
    if nh < 16: nh = 16
    img2 = img.resize((nw, nh), Image.LANCZOS)
    pieces = split_into_pieces(img2) if (nw > 512 or nh > 512) else [(img2, 0, 0)]
    for k, (pimg, ci, cj) in enumerate(pieces):
        fname = '%s_%d.tex' % (idx_key.replace('/', '_').replace('\\', '_'), k)
        write_tex(os.path.join(OUTDIR, fname), pimg, 0, 0, SCALE_FIX, SCALE_FIX)
        reg(idx_key, fname, ci, cj, 0, 0, mv_w, mv_h, SCALE_FIX, SCALE_FIX)

def process_picture(idx_key, src_path, cat):
    img = Image.open(src_path).convert('RGBA')
    mv_w, mv_h = img.size
    nw = pow2_up(int(round(mv_w * SCALE)))
    nh = pow2_up(int(round(mv_h * SCALE)))
    if nw > 512:
        nh = int(nh * 512 / nw)
        nw = 512
    if nh > 512:
        nw = int(nw * 512 / nh)
        nh = 512
    nw = pow2_up(nw); nh = pow2_up(nh)
    if nw == 0: nw = 16
    if nh == 0: nh = 16
    img2 = img.resize((nw, nh), Image.LANCZOS)
    # extra scale = texture px per mv px
    sx = nw * 256 // max(1, mv_w)
    sy = nh * 256 // max(1, mv_h)
    fname = idx_key.replace('/', '_').replace('\\', '_') + '.tex'
    write_tex(os.path.join(OUTDIR, fname), img2, 0, 0, sx, sy)
    reg(idx_key, fname, 0, 0, 0, 0, mv_w, mv_h, sx, sy)

def process_character(idx_key, src_path, cat):
    img = Image.open(src_path).convert('RGBA')
    mv_w, mv_h = img.size
    name = os.path.basename(src_path)
    # MV + GALV_CharacterFrames layout:
    #   $-prefixed (or !$-prefixed) = one big character: width/cframes, height/4
    #   otherwise 4x2 characters: width/(cframes*4), height/8
    #   filename %(n) overrides the 3-frame default to n frames per direction.
    # The old fast path only recognised 576x384 and forced a 32px cell, so the
    # 96px '$kohaku%(8)' fox was cut to a 32px fragment of one frame.
    m = re.search(r'%\((\d+)\)', name)
    cframes = int(m.group(1)) if m else 3
    if cframes < 1:
        cframes = 3
    prefix = re.match(r'^[!$]+', name)
    big = bool(prefix and '$' in prefix.group(0))
    pat_mv_w = mv_w / (cframes if big else cframes * 4)
    pat_mv_h = mv_h / (4 if big else 8)
    sw = max(1, int(round(mv_w * SCALE)))
    sh = max(1, int(round(mv_h * SCALE)))
    # a few test/huge sheets exceed 512: shrink everything uniformly, not by
    # stretching each axis to the next power of two (which used to distort).
    f = min(1.0, 512.0 / sw, 512.0 / sh)
    sw = max(1, int(round(sw * f))); sh = max(1, int(round(sh * f)))
    nw = pow2_up(sw); nh = pow2_up(sh)
    img2 = img.resize((sw, sh), Image.NEAREST)
    canvas = Image.new('RGBA', (nw, nh), (0, 0, 0, 0))
    canvas.paste(img2, (0, 0))
    cw = max(1, int(round(pat_mv_w * SCALE * f)))
    ch = max(1, int(round(pat_mv_h * SCALE * f)))
    fname = idx_key.replace('/', '_').replace('\\', '_') + '.tex'
    write_tex(os.path.join(OUTDIR, fname), canvas, cw, ch, SCALE_FIX, SCALE_FIX)
    reg(idx_key, fname, 0, 0, cw, ch, mv_w, mv_h, SCALE_FIX, SCALE_FIX)

def main():
    os.makedirs(OUTDIR, exist_ok=True)
    for cat, sub in CATS.items():
        src_dir = os.path.join(WORK, sub)
        if not os.path.isdir(src_dir):
            continue
        n = 0
        for fn in sorted(os.listdir(src_dir)):
            if not fn.lower().endswith('.png'):
                continue
            base = os.path.splitext(fn)[0]
            src = os.path.join(src_dir, fn)
            idx_key = cat + '/' + base
            try:
                if cat == 'tilesets':
                    process_sheet(idx_key, src, 48, cat)
                elif cat == 'characters':
                    process_character(idx_key, src, cat)
                elif cat == 'animations':
                    process_sheet(idx_key, src, 192, cat)
                elif cat == 'parallaxes':
                    process_parallax(idx_key, src, cat)
                else:
                    process_picture(idx_key, src, cat)
                n += 1
            except Exception as e:
                print('ERROR %s: %r' % (idx_key, e))
        STATS[cat] = n
        print('%-14s %4d' % (cat, n))

    # write imgidx.bin
    names = sorted(INDEX.keys())
    with open(OUTIDX, 'wb') as f:
        f.write(b'OKIDX')
        f.write(struct.pack('<I', len(names)))
        for name in names:
            e = INDEX[name]
            nb = name.encode('utf-8')
            f.write(struct.pack('<H', len(nb)))
            f.write(nb)
            f.write(struct.pack('<HHHHH', e['cellw'], e['cellh'], e['mv_w'], e['mv_h'], len(e['pieces'])))
            for (fn, c0, r0) in e['pieces']:
                fb = fn.encode('utf-8')
                f.write(struct.pack('<H', len(fb)))
                f.write(fb)
                f.write(struct.pack('<HH', c0, r0))
    total = sum(STATS.values())
    print('total textures: %d, index entries: %d' % (total, len(names)))

if __name__ == '__main__':
    main()
