import sys
sys.path.insert(0,r'E:\Games\古今东西狐狸物语\psp\tools')
import build_font
from PIL import Image,ImageDraw,ImageFont
chars=build_font.gather_text()
fc=ImageFont.truetype(r'E:\Games\古今东西狐狸物语\www\fonts\font_cn.ttf',16)
fr=ImageFont.truetype(r'E:\Games\古今东西狐狸物语\www\fonts\RiiT_F.otf',16)
def mask(f,ch):
    im=Image.new('L',(32,32)); ImageDraw.Draw(im).text((0,0),ch,font=f,fill=255); return im.tobytes()
notdef=mask(fc,'\ufffe')
miss=[c for c in chars if c not in ' \u3000' and mask(fc,c)==notdef]
print('total',len(chars),'missing',len(miss))
print(''.join(miss).encode('unicode_escape').decode())
nofall=[c for c in miss if c!='\u3000' and mask(fr,c)==mask(fr,'\ufffe')]
print('uncovered by RiiT',len(nofall),''.join(nofall).encode('unicode_escape').decode())