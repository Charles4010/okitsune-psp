# -*- coding: utf-8 -*-
"""Build the bitmap CJK font atlas from font_cn.ttf for the PSP port.

Outputs data/font/font%d.tex (T8 pages, 256x256, 16px glyphs) + font.bin.
Glyphs rendered white with black outline; vertex-color tinting at draw time.
"""
import json, os, struct, glob, re
from PIL import Image, ImageFont, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WWW = os.path.join(ROOT, 'www')
DATA = os.path.join(ROOT, 'psp', 'data')
FONT_DIR = os.path.join(DATA, 'font')
TEX_DIR = os.path.join(DATA, 'tex')

GLYPH = 16
CELL = 16
PER_PAGE = 256  # 16x16

# font_cn.ttf (the original CN font) lacks some Traditional/Japanese glyphs
# used by the game data (e.g. the 弉 in 伊弉荷).  Fill those cells from fonts
# with real coverage instead of baking tofu boxes.  U+3000 is skipped at draw
# time (font_draw), so it needs no fallback glyph here.
FALLBACK_FONTS = [
    os.path.join(WWW, 'fonts', 'RiiT_F.otf'),
    r'C:\Windows\Fonts\msyh.ttc',
    r'C:\Windows\Fonts\simsun.ttc',
    r'C:\Windows\Fonts\simhei.ttf',
]
FALLBACK_FONTS = [p for p in FALLBACK_FONTS if os.path.exists(p)]

def glyph_sig(font, ch):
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
    return sorted(chars)

def main():
    os.makedirs(FONT_DIR, exist_ok=True)
    os.makedirs(TEX_DIR, exist_ok=True)
    chars = gather_text()
    print('unique chars:', len(chars))
    font_path = os.path.join(WWW, 'fonts', 'font_cn.ttf')
    try:
        font = ImageFont.truetype(font_path, GLYPH)
    except Exception as e:
        print('font load failed:', e)
        return
    fallbacks = []
    for fp in FALLBACK_FONTS:
        try:
            fallbacks.append(ImageFont.truetype(fp, GLYPH))
        except Exception as e:
            print('fallback font unavailable:', fp, e)
    notdef = glyph_sig(font, '\ufffe')
    fixed = 0
    # measure advances
    pages = []
    page = Image.new('RGBA', (256, 256), (0, 0, 0, 0))
    entries = []
    slot = 0
    for ch in chars:
        if slot >= PER_PAGE:
            pages.append(page)
            page = Image.new('RGBA', (256, 256), (0, 0, 0, 0))
            slot = 0
        gx = (slot % 16) * CELL
        gy = (slot // 16) * CELL
        use_font = font
        if ord(ch) > 0x7f and ch != '\u3000' and glyph_sig(font, ch) == notdef:
            for ff in fallbacks:
                if glyph_sig(ff, ch) != glyph_sig(ff, '\ufffe'):
                    use_font = ff
                    fixed += 1
                    break
        d = ImageDraw.Draw(page)
        # Use the font's real advance (same units: 16 = one 16px glyph cell).
        # Original Window_Base.textWidth() sums Canvas measureText advances:
        # CJK=28px, but ，8.43 / —19.35 / ！7.48 / ASCII varies at 28px.
        try:
            adv = int(round(use_font.getlength(ch)))
        except Exception:
            adv = 8 if ord(ch) < 0x80 else 16
        if adv < 1:
            adv = 1
        d.text((gx, gy - 2), ch, font=use_font, fill=(255, 255, 255, 255),
               stroke_width=1, stroke_fill=(0, 0, 0, 255))
        entries.append((ch, len(pages), slot, adv))
        slot += 1
    if slot:
        pages.append(page)
    # write pages as T8 tex
    from convert_tex import quantize_t8, write_tex
    for i, pg in enumerate(pages):
        write_tex(os.path.join(TEX_DIR, 'font%d.tex' % i), pg, 0, 0, 256, 256)
    # font.bin: sorted by codepoint
    entries.sort(key=lambda e: ord(e[0]))
    with open(os.path.join(FONT_DIR, 'font.bin'), 'wb') as f:
        f.write(b'OKFNT')
        f.write(struct.pack('<I', len(entries)))
        for ch, pg, sl, adv in entries:
            b = ch.encode('utf-8')
            f.write(struct.pack('<I', ord(ch)))
            f.write(struct.pack('<HHH', pg, sl, adv))
    print('pages:', len(pages), 'entries:', len(entries))
    print('missing-glyph cells filled from fallback fonts:', fixed)

if __name__ == '__main__':
    main()
