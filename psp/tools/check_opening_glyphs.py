import json, unicodedata
from PIL import ImageFont, Image, ImageDraw
j=json.load(open(r'E:\Games\古今东西狐狸物语\www\data\Map001.json',encoding='utf-8-sig'))
ev=[e for e in j['events'] if e and e.get('id')==69][0]
txt='';
for c in ev['pages'][0]['list']:
    if c['code']==401: txt += c['parameters'][0]
# strip backslash commands roughly
import re
vis=re.sub(r'\\[A-Za-z]+\[[^\]]*\]|\\[.|^!#<>{}]', '', txt)
vis=vis.replace('\n','').replace(' ','')
chars=sorted(set(vis))
print('visible chars',len(chars)); print(''.join(chars))
fc=ImageFont.truetype(r'E:\Games\古今东西狐狸物语\www\fonts\font_cn.ttf',16)
fr=ImageFont.truetype(r'E:\Games\古今东西狐狸物语\www\fonts\RiiT_F.otf',16)
def sig(f,ch):
    im=Image.new('L',(32,32)); ImageDraw.Draw(im).text((0,0),ch,font=f,fill=255); return im.tobytes()
notdef=sig(fc,'\ufffe')
missing=[ch for ch in chars if ch not in '\n' and ch!=' ' and sig(fc,ch)==notdef]
print('missing in font_cn',len(missing),repr(''.join(missing)))
for ch in missing: print(hex(ord(ch)),repr(ch),'rii has?',sig(fr,ch)!=sig(fr,'\ufffe'))
# also all chars whose font_cn mask is same as .notdef when zoom? compare all
allmiss=[ch for ch in chars if sig(fc,ch)==notdef]
print('all same notdef including spaces',repr(''.join(allmiss)))