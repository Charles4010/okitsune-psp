import os,re,sys
PSP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(PSP, 'tools'))
import convert_tex as ct
from PIL import Image
h=open(os.path.join(PSP, 'src', 'standing_data.h'),encoding='utf-8').read()
ids=re.findall(r'^\{"([^"]+)",', h, re.M)
print('ids',len(ids))
src_dir=os.path.join(ct.WORK,'img','pictures')
out=ct.OUTDIR
done=0; missing=[]; total=0; sizes={}
for idx in ids:
    src=os.path.join(src_dir,idx+'.png')
    if not os.path.isfile(src): missing.append(idx); continue
    im=Image.open(src).convert('RGBA'); mw,mh=im.size
    sc=0.46875
    sw=max(1,int(round(mw*sc))); sh=max(1,int(round(mh*sc)))
    nw=ct.pow2_up(sw); nh=ct.pow2_up(sh)
    if nw>256: nh=max(1,int(round(nh*256/nw))); nw=256
    if nh>256: nw=max(1,int(round(nw*256/nh))); nh=256
    nw=ct.pow2_up(nw); nh=ct.pow2_up(nh)
    im2=im.resize((nw,nh),Image.LANCZOS)
    fname=('pictures_'+idx+'.tex')
    ct.write_tex(os.path.join(out,fname), im2, 0,0, nw*256//max(1,mw), nh*256//max(1,mh))
    total+=os.path.getsize(os.path.join(out,fname))
    sizes[(nw,nh)]=sizes.get((nw,nh),0)+1; done+=1
print('shrank',done,'missing',len(missing),missing[:20],'total bytes',total,'sizes',sorted(sizes.items())[:20])
