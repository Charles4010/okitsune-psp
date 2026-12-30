# -*- coding: utf-8 -*-
"""Check glyph coverage of the opening cutscene (Map001 event 69)."""
import json, os, re, unicodedata, sys
from PIL import ImageFont, Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import WWW, game_font

map_path = os.environ.get('OKITSUNE_MAP_JSON') or os.path.join(WWW, 'data', 'Map001.json')
j = json.load(open(map_path, encoding='utf-8-sig'))
ev = [e for e in j['events'] if e and e.get('id') == 69][0]
txt = ''
for c in ev['pages'][0]['list']:
    if c['code'] == 401:
        txt += c['parameters'][0]
# strip backslash commands roughly
vis = re.sub(r'\\[A-Za-z]+\[[^\]]*\]|\\[.|^!#<>{}]', '', txt)
vis = vis.replace('\n', '').replace(' ', '')
chars = sorted(set(vis))
print('visible chars', len(chars)); print(''.join(chars))
fc = ImageFont.truetype(game_font(), 16)
fr = ImageFont.truetype(os.path.join(WWW, 'fonts', 'RiiT_F.otf'), 16)

def sig(f, ch):
    im = Image.new('L', (32, 32))
    ImageDraw.Draw(im).text((0, 0), ch, font=f, fill=255)
    return im.tobytes()

notdef = sig(fc, '\ufffe')
missing = [ch for ch in chars if ch not in '\n' and ch != ' ' and sig(fc, ch) == notdef]
print('missing in font_cn', len(missing), repr(''.join(missing)))
for ch in missing:
    print(hex(ord(ch)), repr(ch), 'rii has?', sig(fr, ch) != sig(fr, '\ufffe'))
allmiss = [ch for ch in chars if sig(fc, ch) == notdef]
print('all same notdef including spaces', repr(''.join(allmiss)))
