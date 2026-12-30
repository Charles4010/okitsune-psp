# -*- coding: utf-8 -*-
# PSP in-game key guide (v10): PSP buttons only; key prompts in event text now
# use the same mapping (Shift→□, X/C→×, V→R, confirm→○, hide→□, warp→R).
# The old 7-item system menu / XMB save dialog was removed: START/Triangle open
# the original-style item screen, just like Cross.
import struct, os
from PIL import Image, ImageDraw, ImageFont

W, H = 480, 272
BG = (247, 240, 222, 255)
INK = (62, 42, 24)
KEY = (112, 74, 45)
WHITE = (255, 250, 238)
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import PSP, DATA, ui_fonts

# Font discovery is portable: OKITSUNE_FONT=<file> overrides, otherwise scan
# standard OS font directories for common CJK fonts (see paths.py).
FONT = next(iter(ui_fonts()), None)
if not FONT:
    raise SystemExit('No CJK font found. Set OKITSUNE_FONT=/path/to/font.ttf '
                     '(or OKITSUNE_FALLBACK_FONTS, or put font_cn.ttf under WWW/fonts).')
ft = ImageFont.truetype(FONT, 18)
fk = ImageFont.truetype(FONT, 12)
fd = ImageFont.truetype(FONT, 13)
fs = ImageFont.truetype(FONT, 10)

canvas = Image.new('RGBA', (W, H), BG)
d = ImageDraw.Draw(canvas)
d.rounded_rectangle((6, 6, W-6, H-6), radius=10, outline=(148, 111, 70), width=2)
d.text((16, 10), '按键操作说明（PSP 版）', font=ft, fill=INK)
d.line((16, 34, W-16, 34), fill=(174, 138, 99), width=1)

rows = [
    ('方向键 / 摇杆', '移动（不会触发对话或调查）'),
    ('○', '确认 / 调查 / 继续对话'),
    ('○（按住）', '快速播放对话（快进）'),
    ('×', '取消 / 返回；地图上打开物品栏'),
    ('□', '攻击（同原版 Shift）；按住移动 = 冲刺'),
    ('□（对话中）', '隐藏 / 显示窗口，欣赏立绘'),
    ('R（地图）', '传送（需先取得传送魔宝石）'),
    ('△ / START', '打开物品栏（同 ×；无系统存档菜单）'),
    ('SELECT', '按键说明'),
    ('L / R（物品栏）', '切换 物品 / 重要物品 标签'),
]
y = 39
for key, desc in rows:
    kw = max(78, int(d.textlength(key, font=fk)) + 16)
    d.rounded_rectangle((16, y, 16 + kw, y + 17), radius=5, fill=KEY)
    d.text((16 + (kw - d.textlength(key, font=fk)) / 2, y + 2), key, font=fk, fill=WHITE)
    d.text((134, y + 2), desc, font=fd, fill=INK)
    y += 19

d.line((16, 242, W-16, 242), fill=(174, 138, 99), width=1)
d.text((16, 247), '游戏内按键提示已全部改为 PSP 按键；○长按快进、□隐藏窗口、R传送。', font=fs, fill=INK)

os.makedirs(os.path.join(PSP, 'screenshots'), exist_ok=True)
canvas.save(os.path.join(PSP, 'screenshots', 'psp_keyguide.png'))
big = Image.new('RGBA', (512, 512), (0, 0, 0, 0))
big.paste(canvas, (0, 0))
out = b'OKTX' + struct.pack('<I', 1) + bytes([2, 0]) + struct.pack('<HHHH', 0, 0, 0, 0) + struct.pack('<HH', 128, 113) + struct.pack('<HHH', 512, 512, 0) + b'\0' * 1024 + big.tobytes()
mirror = os.environ.get('OKITSUNE_MIRROR_TEX', '')
for dd in ([os.path.join(DATA, 'tex')] + ([mirror] if mirror else [])):
    os.makedirs(dd, exist_ok=True)
    open(os.path.join(dd, 'keyguide.tex'), 'wb').write(out)
print('keyguide v10 PSP buttons (no XMB system menu)')
