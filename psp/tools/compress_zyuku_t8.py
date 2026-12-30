import struct, shutil, os
import sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import DATA, WORK
base = os.path.join(DATA, 'tex')
bak = os.path.join(WORK, 'tex_round30_orig_zyuku')
os.makedirs(bak, exist_ok=True)
def quantize_t8(img):
    px = img.load(); w,h = img.size
    q = img.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    pal = q.getpalette()
    qpx = q.load(); amap = {}
    for y in range(0,h,max(1,h//64)):
        for x in range(0,w,max(1,w//64)):
            i=qpx[x,y]; amap[i]=max(amap.get(i,0), px[x,y][3])
    rgba=[]
    for i in range(256):
        r=pal[i*3];g=pal[i*3+1];b=pal[i*3+2]; a=amap.get(i,0)
        if a<8: a=0;r=g=b=0
        rgba.append((r,g,b,a))
    return q, rgba
for i in range(4):
    p=os.path.join(base,'parallaxes_!zyuku_%d.tex'%i); b=open(p,'rb').read()
    fmt=b[8]; w,h=struct.unpack_from('<HH',b,22)
    assert fmt==2, (i,fmt)
    bk=os.path.join(bak,'parallaxes_!zyuku_%d.tex'%i)
    if not os.path.exists(bk): open(bk,'wb').write(b)
    rgba=Image.frombytes('RGBA',(w,h),b[1052:1052+w*h*4])
    q,pal=quantize_t8(rgba); data=q.tobytes()
    hdr=bytearray(b[:28]); hdr[8]=0
    out=bytes(hdr)+b''.join(bytes(x) for x in pal)+data
    open(p,'wb').write(out)
    print(i,w,h,'->',len(out),len(b))
