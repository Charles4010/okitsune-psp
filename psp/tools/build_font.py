# -*- coding: utf-8 -*-
"""Build the PSP bitmap CJK font atlases from the original game's font.

Two strikes are generated into data/font/font.bin and data/tex/font*.tex:

  1. Legacy 16px strike ("font0..N.tex", 256x256 RGBA8888, 16x16 cells).
     This is the historical atlas, kept bit-for-bit compatible so every
     existing caller that is not the 13.125px body text (menus 0.8/0.9/1.0,
     battle 0.85/0.9, title 0.625/1.4, the 10px speaker name) renders exactly
     as before.  It is still emitted by the original algorithm below.

  2. Native 13.125px strike ("font13_0..N.tex", 256x256 RGBA8888, variable
     bounding boxes).  The original game draws 28px glyphs with a 4px outline
     on a 1024x576 screen.  At 480x272 that is 13.125px text (FONT_SCALE =
     13.125/16), so each glyph is rasterised here at 28px with Pillow
     (fill white, stroke black, stroke_width=2 after the 4px canvas stroke
     being centred on the path), downsampled by 480/1024 = 0.46875 with
     LANCZOS, trimmed to its alpha bounding box (alpha < 8 dropped to kill
     resampling ringing) and packed with MaxRects.  font_draw() blits these
     1:1 at integer pixel positions when the requested em is 13.125px, so
     the text is never resampled at runtime.  ASCII/digits/punctuation are
     drawn at their natural width (the legacy path squeezes them to their
     advance, which made "147 钱" look narrow and distorted).

font.bin layout (little endian):
    "OKFNT" u32 n16
        n16 * { cp u32, page u16, slot u16, adv u16 }        (legacy 16px)
    "OKF13" u32 n13                                          (extension)
        n13 * { cp u32, page u16, x u16, y u16, w u16, h u16,
                xoff s16, yoff s16, adv u16 }                  (native 13.125px)
  xoff/yoff are 1/16-pixel offsets of the bitmap's top-left corner from the
  glyph pen origin; x,y,w,h is the bitmap rectangle inside font13_page.
  Glyphs without a bitmap (space, fullwidth space, newline) have w=h=0 and
  page=0xffff.  Old readers that only know the OKFNT table keep working.
  The v1 table is byte-identical to the previous data/font/font.bin except for
  the advances of U+2764 "❤" (8 -> 16) and U+221E "∞" (10 -> 16): those two
  glyphs are absent from the game font and are now drawn from a symbol
  fallback in the native strike, so they need their real advance.  The legacy
  font0..N.tex pages themselves are unchanged (byte-identical).

All characters are rendered white with a black outline; the vertex colour
modulates the texture at draw time (white -> requested colour, outline stays
black) exactly like the legacy atlas.
"""
import json, os, struct, glob, re, sys
from PIL import Image, ImageFont, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import WWW, DATA, SRC, game_font, system_fonts
from convert_tex import write_tex

FONT_DIR = os.path.join(DATA, 'font')
TEX_DIR = os.path.join(DATA, 'tex')

# ---- legacy 16px strike ---------------------------------------------------
GLYPH = 16
CELL = 16
PER_PAGE = 256  # 16x16 cells

# ---- native 13.125px strike ----------------------------------------------
NATIVE_EM = 13.125            # 28px @ 1024 -> 480 (FONT_SCALE = 13.125/16)
NATIVE_SRC_PX = 28            # original game font size at 1024x576
NATIVE_SCALE = NATIVE_EM / NATIVE_SRC_PX   # 480/1024 = 0.46875
NATIVE_STROKE = 2             # original 4px canvas stroke / 2 (centred, so ~2px outside)
# The browser's 28px canvas glyphs carry slightly more white weight than
# Pillow/FreeType's fill.  Two extra fill-only passes shifted by 0.4 source px
# restore the original weight: measured on the opening line 4, the number of
# pixels at the text core colour (246,242,239) at 480x272 is 694 vs 698 in the
# original 1024x576 screenshot scaled to 480 (Pillow alone: 419).
NATIVE_FILL_EMBOLDEN = 0.4
NATIVE_PAGE = 256
NATIVE_ALPHA_MIN = 8          # LANCZOS ringing threshold (1/255 units)
NATIVE_EXT_MAGIC = b'OKF13'

# font_cn.ttf (the original CN font) lacks some Traditional/Japanese glyphs
# used by the game data (e.g. the 弉 in 伊弉荷).  Fill those cells from fonts
# with real coverage instead of baking tofu boxes.  U+3000 is skipped at draw
# time (font_draw), so it needs no fallback glyph here.
FALLBACK_FONTS = [os.path.join(WWW, 'fonts', 'RiiT_F.otf')] + system_fonts()
FALLBACK_FONTS = [p for p in FALLBACK_FONTS if os.path.exists(p)]
# Keep the system-font fallback order deterministic and identical to the data
# that shipped in font.bin (msyh first): a directory scan returns fonts in
# alphabetical order, where SourceHanSans sorts before msyh, which changed 14
# rare fallback glyphs (à è é 嚯 瘆 觑 ...) in the legacy atlas.
_FB_ORDER = ('msyh.ttc', 'msyh.ttf', 'simsun.ttc', 'simhei.ttf',
             'NotoSansCJK-Regular.ttc', 'NotoSansCJKsc-Regular.otf',
             'NotoSansSC-Regular.otf', 'SourceHanSansSC-Regular.otf',
             'SourceHanSansCN-Regular.otf', 'wqy-zenhei.ttc',
             'wqy-microhei.ttc', 'DroidSansFallbackFull.ttf',
             'PingFang.ttc', 'STHeiti Light.ttc')
def _fb_rank(p):
    name = os.path.basename(p)
    return (_FB_ORDER.index(name) if name in _FB_ORDER else len(_FB_ORDER), p.lower())
if FALLBACK_FONTS:
    FALLBACK_FONTS = [FALLBACK_FONTS[0]] + sorted(FALLBACK_FONTS[1:], key=_fb_rank)


def _sig(font, ch):
    im = Image.new('L', (32, 32))
    ImageDraw.Draw(im).text((0, 0), ch, font=font, fill=255)
    return im.tobytes()


def gather_text():
    chars = set()
    def add(s):
        if s:
            for ch in s:
                chars.add(ch)
    def walk(o):
        if isinstance(o, str):
            add(o)
        elif isinstance(o, dict):
            for v in o.values():
                walk(v)
        elif isinstance(o, list):
            for v in o:
                walk(v)
    # data json files (plain text)
    for p in sorted(glob.glob(os.path.join(WWW, 'data', '*.json'))):
        try:
            with open(p, 'r', encoding='utf-8') as f:
                obj = json.load(f)
            walk(obj)
        except Exception as e:
            print('skip', p, e)
    # hardcoded engine strings (Chinese UI)
    for s in ['古今东西狐狸物语', '继续游戏', '新的开始', '读取存档', '存档', '设置', '确定', '取消',
              '开始游戏', '回到标题', '保存成功', '读取成功', '是否覆盖该存档？', '空的存档',
              '物品', '技能', '装备', '状态', '队伍', '金钱', '等级', '经验值', '攻击', '防御',
              '逃跑', '胜利', '败北', '正在载入', '按○键继续', '画面缩放', '声音', '音效', '背景音乐',
              '全部恢复', '是', '否', '购买', '出售', '离开', '持有', '数量', '金钱不足', '无法使用',
              '新游戏', '继续', '删除存档', '确定要删除吗', '获得', '失去了', '剧情', '战斗', '菜单',
              '下一页', '上一页', '步行', '奔跑', '强制移动', '等待', '战斗处理', '游戏结束',
              '存档成功', '读档成功', '没有存档', '文件', '剩余', '回合', '选单', '地图', '消息',
              'HP', 'MP', 'TP', '经验', '钱', '攻击力', '防御力', '魔法攻击', '魔法防御', '敏捷', '幸运',
              '武器', '防具', '重要物品', '普通物品', '已装备', '最强装备', '全部卸下',
              '遇敌', '移动', '等待中', '自动', '事件', '并行处理', '自动执行', '接触', '按确定键',
              '天气：无', '天气：雨', '天气：风暴', '天气：雪', '雾', '版本', '载入失败', '数据缺失',
              '请检查数据文件', '确定要退出游戏吗', '音量', '显示', '字幕', '是/否', '提示']:
        add(s)
    # ASCII basics
    for ch in ''.join(chr(c) for c in range(0x20, 0x7f)):
        chars.add(ch)
    # full-width space and common punctuation
    for ch in '，。、；：？！（）【】《》「」『』—…·“”‘’～￥％＆＋－＝／＠＃＊×÷→←↑↓→♥★☆■□▲△●○◆◇':
        chars.add(ch)
    # string literals in the PSP C sources (UI labels added after the data was
    # extracted, e.g. new item screen labels, must not become tofu).
    for p in sorted(glob.glob(os.path.join(SRC, '*.c')) + glob.glob(os.path.join(SRC, '*.h'))):
        try:
            with open(p, 'r', encoding='utf-8', errors='replace') as f:
                s = f.read()
        except OSError:
            continue
        s = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
        s = re.sub(r'//[^\n]*', '', s)
        for m in re.finditer(r'"((?:[^"\\]|\\.)*)"', s):
            add(m.group(1))
    return sorted(chars)


def load_fonts(size):
    """Primary game font + fallbacks at one pixel size.  None if unavailable."""
    out = []
    for path in [game_font()] + FALLBACK_FONTS:
        try:
            out.append(ImageFont.truetype(path, size))
        except Exception as e:
            if not out:
                print('font load failed:', path, e)
            out.append(None)
    return out


def maxrects_pack(boxes, W=NATIVE_PAGE, H=NATIVE_PAGE):
    """Pack (key, w, h) rects into WxH pages with MaxRects best-short-side-fit.
    Returns a list of pages, each a list of (key, x, y, w, h)."""
    items = sorted(boxes, key=lambda b: (-b[2], -b[1], b[0]))
    pages = []
    cur = []
    free = [(0, 0, W, H)]
    for key, w, h in items:
        best = None
        for (fx, fy, fw, fh) in free:
            if w <= fw and h <= fh:
                score = (min(fw - w, fh - h), max(fw - w, fh - h))
                if best is None or score < best[0]:
                    best = (score, fx, fy, fw, fh)
        if best is None:
            pages.append(cur)
            cur = []
            free = [(0, 0, W, H)]
            best = ((0, 0), 0, 0, W, H)
        _, fx, fy, fw, fh = best
        cur.append((key, fx, fy, w, h))
        newfree = []
        for (rx, ry, rw, rh) in free:
            if fx >= rx + rw or fx + w <= rx or fy >= ry + rh or fy + h <= ry:
                newfree.append((rx, ry, rw, rh))
                continue
            if fx > rx:
                newfree.append((rx, ry, fx - rx, rh))
            if fx + w < rx + rw:
                newfree.append((fx + w, ry, rx + rw - fx - w, rh))
            if fy > ry:
                newfree.append((rx, ry, rw, fy - ry))
            if fy + h < ry + rh:
                newfree.append((rx, fy + h, rw, ry + rh - fy - h))
        newfree = [r for r in newfree if r[2] > 0 and r[3] > 0]
        keep = []
        for i, r in enumerate(newfree):
            contained = False
            for j, r2 in enumerate(newfree):
                if i == j:
                    continue
                if (r[0] >= r2[0] and r[1] >= r2[1] and
                        r[0] + r[2] <= r2[0] + r2[2] and r[1] + r[3] <= r2[1] + r2[3]):
                    if r != r2 or i > j:
                        contained = True
                        break
            if not contained:
                keep.append(r)
        free = keep
    if cur:
        pages.append(cur)
    return pages


def render_native_glyph(ch, font28):
    """Rasterise one glyph exactly like the original 28px canvas text, then
    downsample to 480x272 scale.  Returns (RGBA bitmap, xoff, yoff) where the
    offsets are in pixels relative to the pen origin (ascender top-left)."""
    for canvas, pad in ((96, 20), (128, 36), (160, 52)):
        im = Image.new('RGBA', (canvas, canvas), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.text((pad, pad), ch, font=font28,
               fill=(255, 255, 255, 255),
               stroke_width=NATIVE_STROKE,
               stroke_fill=(0, 0, 0, 255))
        if NATIVE_FILL_EMBOLDEN > 0:
            # thicken the white core (not the outline) by a fraction of a
            # source pixel in x and y, matching the browser's heavier fill
            for (ox, oy) in ((NATIVE_FILL_EMBOLDEN, 0), (0, NATIVE_FILL_EMBOLDEN)):
                d.text((pad + ox, pad + oy), ch, font=font28,
                       fill=(255, 255, 255, 255))
        bb = im.getbbox()
        if bb is None:
            return None
        # leave 2 source pixels of transparent margin so the resampler never
        # clips ink at the canvas edge
        if bb[0] >= 2 and bb[1] >= 2 and bb[2] <= canvas - 2 and bb[3] <= canvas - 2:
            break
    else:
        return None
    size = int(round(canvas * NATIVE_SCALE))
    small = im.resize((size, size), Image.LANCZOS)
    anchor = pad * NATIVE_SCALE
    alpha = small.getchannel('A')
    mask = alpha.point(lambda v: 255 if v >= NATIVE_ALPHA_MIN else 0)
    sb = mask.getbbox()
    if sb is None:
        return None
    crop = small.crop(sb)
    # drop resampling ringing: anything below the alpha threshold becomes
    # fully transparent (RGB zeroed so a stray texel can never be sampled).
    px = crop.load()
    w, h = crop.size
    for y in range(h):
        for x in range(w):
            if px[x, y][3] < NATIVE_ALPHA_MIN:
                px[x, y] = (0, 0, 0, 0)
    xoff = sb[0] - anchor
    yoff = sb[1] - anchor
    return crop, xoff, yoff


def clean_tex(keep_legacy, keep_native):
    """Remove stale atlas pages (font0..N and font13_0..N) outside the new sets."""
    for p in glob.glob(os.path.join(TEX_DIR, 'font*.tex')):
        name = os.path.basename(p)
        m = re.match(r'^font(\d+)\.tex$', name)
        if m:
            if int(m.group(1)) >= keep_legacy:
                os.remove(p)
            continue
        m = re.match(r'^font13_(\d+)\.tex$', name)
        if m:
            if int(m.group(1)) >= keep_native:
                os.remove(p)


def main():
    os.makedirs(FONT_DIR, exist_ok=True)
    os.makedirs(TEX_DIR, exist_ok=True)
    chars = gather_text()
    print('unique chars:', len(chars))

    fonts16 = load_fonts(GLYPH)
    fonts28 = load_fonts(NATIVE_SRC_PX)
    font = fonts16[0]
    if font is None:
        print('primary font unavailable:', game_font())
        return

    # signature caches (the legacy fallback decision is evaluated at 16px,
    # exactly like the original builder)
    sig16 = [dict() for _ in fonts16]
    def glyph_sig16(i, ch):
        c = sig16[i]
        if ch not in c:
            c[ch] = _sig(fonts16[i], ch)
        return c[ch]
    notdef16 = [glyph_sig16(i, '\ufffe') for i in range(len(fonts16))]

    def pick_font(ch):
        """Legacy fallback selection: first fallback with real coverage."""
        if ord(ch) <= 0x7f or ch == '\u3000':
            return 0
        if glyph_sig16(0, ch) != notdef16[0]:
            return 0
        for i in range(1, len(fonts16)):
            if fonts16[i] is not None and glyph_sig16(i, ch) != notdef16[i]:
                return i
        return 0

    font_index = {ch: pick_font(ch) for ch in chars}
    fallback_used = sum(1 for ch in chars if font_index[ch] != 0)
    missing_primary = sum(1 for ch in chars if ch not in ' \u3000' and glyph_sig16(0, ch) == notdef16[0])

    # ---------------- symbol fallbacks (native strike only) ------------------
    # A few visible glyphs are missing from the game font *and* from every CJK
    # fallback: U+2764 "❤" appears in 17 dialogue lines, U+221E "∞" in a
    # common-event string.  Segoe UI Symbol / MS Gothic cover them.  They are
    # only used for the native 13.125px strike (and to give that glyph a
    # correct advance: the legacy table carries 8/10 units because the game
    # font's missing-glyph advance was measured instead).  The legacy glyph
    # cells stay untouched, so font0..N.tex remain byte-identical.
    extra_fonts16, extra_fonts28 = [], []
    _font_dirs = []
    for _p in [os.path.dirname(p) for p in FALLBACK_FONTS] + [os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts')]:
        if _p and _p not in _font_dirs:
            _font_dirs.append(_p)
    _seen_sym = set()
    for _d in _font_dirs:
        for _name in ('seguisym.ttf', 'msgothic.ttc', 'seguiemj.ttf'):
            _p = os.path.join(_d, _name)
            if _p in _seen_sym or not os.path.exists(_p):
                continue
            _seen_sym.add(_p)
            try:
                _f16 = ImageFont.truetype(_p, GLYPH)
                _f28 = ImageFont.truetype(_p, NATIVE_SRC_PX)
            except Exception:
                continue
            extra_fonts16.append(_f16)
            extra_fonts28.append(_f28)
    if extra_fonts16:
        print('symbol fallbacks:', ', '.join(os.path.basename(p) for p in _seen_sym))

    def primary_missing(ch):
        """True when the game font itself lacks this non-ASCII glyph."""
        return ord(ch) > 0x7f and ch != '\u3000' and glyph_sig16(0, ch) == notdef16[0]

    # ---------------- native 13.125px strike --------------------------------
    # Per glyph, pick the first font that really rasterises it at 28px: the
    # legacy-chosen font first, then the other CJK fallbacks, then the symbol
    # fallbacks.  Glyphs that the legacy table measured with the game font's
    # missing-glyph advance (∞, ❤) get their advance corrected to the font
    # that actually drew them.
    sig28 = [dict() for _ in fonts28]
    def glyph_sig28(i, ch):
        if fonts28[i] is None:
            return None
        c = sig28[i]
        if ch not in c:
            c[ch] = _sig(fonts28[i], ch)
        return c[ch]
    notdef28 = [glyph_sig28(i, '\ufffe') for i in range(len(fonts28))]
    sig28_ext = [dict() for _ in extra_fonts28]
    def glyph_sig28_ext(i, ch):
        c = sig28_ext[i]
        if ch not in c:
            c[ch] = _sig(extra_fonts28[i], ch)
        return c[ch]
    notdef28_ext = [glyph_sig28_ext(i, '\ufffe') for i in range(len(extra_fonts28))]

    def covers28(kind, i, ch):
        if kind == 'ext':
            return glyph_sig28_ext(i, ch) != notdef28_ext[i]
        return fonts28[i] is not None and glyph_sig28(i, ch) != notdef28[i]

    adv_override = {}
    native = {}           # ch -> (bitmap, xoff_fixed16, yoff_fixed16)
    native_skip = []
    for ch in chars:
        if ch in '\n\r \u3000\u00a0':
            continue
        idx = font_index[ch]
        if primary_missing(ch):
            cand = ([('reg', idx)] if idx != 0 else [])
            cand += [('reg', i) for i in range(1, len(fonts28)) if i != idx]
            cand += [('ext', j) for j in range(len(extra_fonts28))]
            cand.append(('reg', 0))          # last resort: legacy tofu cell
        else:
            cand = [('reg', idx)]
            cand += [('reg', i) for i in range(1, len(fonts28)) if i != idx]
            cand += [('ext', j) for j in range(len(extra_fonts28))]
            if idx != 0:
                cand.append(('reg', 0))
        chosen = None
        for kind, i in cand:
            f = extra_fonts28[i] if kind == 'ext' else fonts28[i]
            if f is None:
                continue
            if not (kind == 'reg' and i == 0) and not covers28(kind, i, ch):
                continue
            r = render_native_glyph(ch, f)
            if r is not None:
                chosen = (kind, i, r)
                break
        if chosen is None:
            native_skip.append(ch)
            continue
        kind, i, (bmp, xoff, yoff) = chosen
        native[ch] = (bmp, int(round(xoff * 16)), int(round(yoff * 16)))
        if (kind, i) != ('reg', idx):
            f16 = extra_fonts16[i] if kind == 'ext' else fonts16[i]
            try:
                a = int(round(f16.getlength(ch)))
                if a >= 1:
                    adv_override[ch] = a
            except Exception:
                pass

    # ---------------- legacy 16px strike (historical algorithm) -------------
    pages = []
    page = Image.new('RGBA', (256, 256), (0, 0, 0, 0))
    entries = []          # (ch, page, slot, adv16)
    slot = 0
    for ch in chars:
        if slot >= PER_PAGE:
            pages.append(page)
            page = Image.new('RGBA', (256, 256), (0, 0, 0, 0))
            slot = 0
        gx = (slot % 16) * CELL
        gy = (slot // 16) * CELL
        use_font = fonts16[font_index[ch]]
        d = ImageDraw.Draw(page)
        # Use the font's real advance (same units: 16 = one 16px glyph cell).
        # Original Window_Base.textWidth() sums Canvas measureText advances:
        # CJK=28px, but ，8.43 / —19.35 / ！7.48 / ASCII varies at 28px.
        try:
            adv = int(round(use_font.getlength(ch)))
        except Exception:
            adv = 8 if ord(ch) < 0x80 else 16
        adv = adv_override.get(ch, adv)
        if adv < 1:
            adv = 1
        d.text((gx, gy - 2), ch, font=use_font, fill=(255, 255, 255, 255),
               stroke_width=1, stroke_fill=(0, 0, 0, 255))
        entries.append((ch, len(pages), slot, adv))
        slot += 1
    if slot:
        pages.append(page)

    boxes = [(ch, bmp.width, bmp.height) for ch, (bmp, _xo, _yo) in native.items()]
    npages = maxrects_pack(boxes)
    nbitmaps = []
    for pi, pg in enumerate(npages):
        im = Image.new('RGBA', (NATIVE_PAGE, NATIVE_PAGE), (0, 0, 0, 0))
        for ch, x, y, w, h in pg:
            im.paste(native[ch][0], (x, y))
        nbitmaps.append(im)

    # ---------------- write textures ---------------------------------------
    clean_tex(len(pages), len(nbitmaps))
    for i, pg in enumerate(pages):
        # legacy call shape: write_tex(path, img, 0, 0, 256, 256) -> fmt 2
        write_tex(os.path.join(TEX_DIR, 'font%d.tex' % i), pg, 0, 0, 256, 256)
    for i, pg in enumerate(nbitmaps):
        write_tex(os.path.join(TEX_DIR, 'font13_%d.tex' % i), pg, 0, 0, 256, 256)

    # ---------------- write font.bin ---------------------------------------
    native_rect = {}
    for pi, pg in enumerate(npages):
        for ch, x, y, w, h in pg:
            native_rect[ch] = (pi, x, y, w, h)

    entries.sort(key=lambda e: ord(e[0]))
    native_entries = []
    for ch, _pg, _sl, adv in entries:
        r = native_rect.get(ch)
        if r is None:
            native_entries.append((ch, 0xffff, 0, 0, 0, 0, 0, 0, adv))
        else:
            bmp, xo, yo = native[ch]
            native_entries.append((ch, r[0], r[1], r[2], r[3], r[4], xo, yo, adv))

    with open(os.path.join(FONT_DIR, 'font.bin'), 'wb') as f:
        f.write(b'OKFNT')
        f.write(struct.pack('<I', len(entries)))
        for ch, pg, sl, adv in entries:
            f.write(struct.pack('<IHHH', ord(ch), pg, sl, adv))
        f.write(NATIVE_EXT_MAGIC)
        f.write(struct.pack('<I', len(native_entries)))
        for ch, pg, x, y, w, h, xo, yo, adv in native_entries:
            f.write(struct.pack('<IHHHHHhhH', ord(ch), pg, x, y, w, h, xo, yo, adv))

    print('legacy 16px   : pages=%d entries=%d' % (len(pages), len(entries)))
    print('native 13.125 : pages=%d glyphs=%d skipped=%d' %
          (len(nbitmaps), len(native), len(native_skip)))
    print('missing-glyph cells filled from fallback fonts:', fallback_used,
          '(primary missing %d)' % missing_primary)
    if native_skip:
        print('native skipped:', ''.join(native_skip).encode('unicode_escape').decode())
    fill = [round(sum(w * h for _ch, _x, _y, w, h in pg) / (NATIVE_PAGE * NATIVE_PAGE), 3) for pg in npages]
    print('native page fill:', fill)


if __name__ == '__main__':
    main()
