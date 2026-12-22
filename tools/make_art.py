"""GARGOYLE: cuts the dungeon out of the pictures in tools/art (rooms, monsters, the title) and draws the knobs and the
stone: -> res/art/*.png and src/Geo.inc. Run it only when a picture changes: python3 tools/make_art.py (numpy, opencv, pillow)"""
import cv2,numpy as np,base64,json
import os,sys
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
A=ROOT+'/tools/art/'; OUT=ROOT+'/res/art/'
s=cv2.imread(A+'scenes.png');sp=cv2.imread(A+'splash.png')
names=['orc','dragon','orb','skel','slime','behold','gold','water'];o={}
def jpg(n,i): cv2.imwrite(OUT+n+'.png',i,[cv2.IMWRITE_PNG_COMPRESSION,9])
def pal(i,k):
    from PIL import Image
    ch=i.shape[2]; im=Image.fromarray(cv2.cvtColor(i[:,:,:3],cv2.COLOR_BGR2RGB)).quantize(k,dither=Image.Dither.NONE).convert('RGB')
    r=cv2.cvtColor(np.array(im),cv2.COLOR_RGB2BGR); return np.dstack([r,i[:,:,3]]) if ch==4 else r
D={'orc':(94,273,106,222),'dragon':(108,255,106,222),'orb':(113,250,108,225),'skel':(109,274,106,222),'slime':(111,248,106,218),'behold':(102,246,104,225),'gold':(111,250,106,222),'water':(119,250,106,205)}
MB={'orc':(88,116,172,184),'dragon':(103,122,152,134),'orb':(132,144,98,148),'skel':(120,112,142,176),'slime':(98,132,154,110),'behold':(104,82,142,146),'gold':(86,134,146,132),'water':(112,116,136,114)}
# where the painted torches burn: middle, lowest row, width. The plugin burns its own fire there (src/Fire.h)
FLAMES={'orc':((25,136,34),(326,136,34)),'orb':((45,181,20),(311,181,20)),'skel':((27,136,32),(334,140,24)),'slime':((28,146,24),(322,146,24)),'gold':((28,142,34),(327,142,32)),'water':((39,146,24),(334,143,26))}
def noflame(im,cx,base,w,tall):
    """the flame out of the picture: dark bricks in its place (its own shape and a rim, no more)"""
    h,W=im.shape[:2]; H=w*tall; yy,xx=np.mgrid[0:h,0:W].astype(np.float32); u=(base-yy)/H; prof=np.interp(u,[-.02,0,.12,.28,.45,.62,.8,1.0,1.02],[0,.50,.60,.62,.52,.36,.24,.14,0])*w
    m=(np.abs(xx-cx)<=prof)&(u>=0)&(prof>0); rg=np.random.default_rng(int(cx*7+base)); bh=max(8,int(w*.46)); r=((yy-base+400*bh)//bh).astype(int); bw=bh*1.45; off=(r%2)*bw*.5+(r*37%5); c=((xx-cx+off+4000)//bw).astype(int)
    tone=.75+.5*((r*7919+c*104729)%97)/97.; fy=(yy-base+400*bh)%bh; fx=(xx-cx+off+4000)%bw; d=.9*cv2.resize(rg.normal(0,1,(h,W)).astype(np.float32),(W,h)); l=tone*(1+.10*d)
    e=max(1,round(bh*.09)); l=np.where((fy<e)|(fx<e),.18,np.where((fy<2*e)|(fx<2*e),l*1.5,np.where(fy>bh-1-e,l*.6,l)))
    g3=cv2.resize(rg.normal(0,1,(h//3+1,W//3+1)).astype(np.float32),(W,h),interpolation=cv2.INTER_NEAREST); l=l*(1+.20*g3); near=np.exp(-(((xx-cx)/(w*.8))**2+((yy-base+w*.4)/(w*1.1))**2)); col=np.dstack([22+2*near,24+13*near,31+30*near])*l[...,None]
    if w==20:                                                            # the shrine's columns: their own fluting goes on
        t=int(base-H)-1; k=np.clip(t-(np.abs(((yy-t).astype(int))%22-11)),0,h-1).astype(int); col=im[k,np.arange(W)[None,:].repeat(h,0)]*.75
    return np.where(m[...,None],np.clip(col,0,255),im).astype(np.uint8)
SPLASHF=((39,181,40,2.0),(601,181,40,2.0),(186,119,18,2.0),(454,119,18,2.0))
geo={};big=[]
for k,n in enumerate(names):
    x=[14,398,782,1166][k%4]; y=16 if k<4 else 526
    im=s[y+2:y+339,x+1:x+354].copy(); h,w=im.shape[:2]
    bx=MB[n]; m=np.zeros((h,w),np.uint8); q=im.copy()
    bm,fm=np.zeros((1,65)),np.zeros((1,65)); cv2.grabCut(q,m,bx,bm,fm,3,cv2.GC_INIT_WITH_RECT)
    if n=='orc':
        for e in((222,204,25,32),(146,272,16,9),(214,273,15,10),(136,250,10,14),(212,250,10,14)): cv2.ellipse(m,(e[0],e[1]),(e[2],e[3]),0,0,360,1,-1)
    if n=='orb': cv2.fillPoly(m,[np.array([[150,214],[212,214],[212,232],[204,236],[204,258],[216,268],[216,272],[146,272],[146,268],[158,258],[158,236],[150,232]])],1)
    if n=='orc': m[262:300,163:199]=0; m[282:]=0
    if n in('orc','orb'): cv2.grabCut(q,m,None,bm,fm,3,cv2.GC_INIT_WITH_MASK)
    fg=((m==1)|(m==3)).astype(np.uint8)
    l,r,t,b=D[n]; lum=im.max(2); door=np.zeros_like(fg); door[t+3:b-6,l+4:r-4]=1
    inbox=np.zeros_like(fg); inbox[bx[1]:bx[1]+bx[3],bx[0]:bx[0]+bx[2]]=1
    fg=np.where((door>0)&(inbox>0),(lum>46).astype(np.uint8),fg)*inbox
    fg=cv2.morphologyEx(fg,cv2.MORPH_CLOSE,np.ones((5,5),np.uint8))
    if n=='skel':                                                        # the doorstep cut through a thigh and the shield
        cv2.ellipse(fg,(233,195),(20,27),0,0,360,1,-1); t2=np.zeros_like(fg); cv2.line(t2,(204,212),(217,240),1,13); fg|=(t2>0)&(lum>105)
        fg=cv2.morphologyEx(fg,cv2.MORPH_CLOSE,np.ones((3,3),np.uint8))
    if n=='gold': fg[:,:86+43]=0; fg[:,86+142:]=0                        # the chest alone, not the piles behind it
    if n=='slime':                                                       # its own outline, without what floats beside it (drops are drawn)
        ys=np.arange(110); R=np.interp(ys,[0,45,60,70,80,90,109],[112,111,117,124,133,147,147]); Lf=np.interp(ys,[0,45,60,70,80,90,109],[44,46,38,28,18,9,9])
        for y in range(110): fg[132+y,:98+int(Lf[y])]=0; fg[132+y,98+int(R[y])+1:]=0
    nc,lab,stt,_=cv2.connectedComponentsWithStats(fg)
    if nc>1:
        mx=stt[1:,4].max(); 
        for i in range(1,nc):
            if stt[i,4]<max(14,mx*.004): fg[lab==i]=0
    foot=int(np.where(fg.any(1))[0].max())
    mon=np.dstack([im,fg*255])
    dm=cv2.dilate(fg,np.ones((13,13),np.uint8))
    bgd=im.copy(); mir=im[:,::-1]; mm=dm[:,::-1]
    sh=int(round((l+r)-(w-1))); Mx=np.float32([[1,0,sh],[0,1,0]]); mir=cv2.warpAffine(mir,Mx,(w,h),borderMode=cv2.BORDER_REFLECT); mm=cv2.warpAffine(mm,Mx,(w,h),borderValue=1)
    if n=='behold': dm[78:t+4,118:232]=1
    if n in('dragon','water'): dm[t:b-4,l-4:l+4]=1
    todo=dm>0; bad=dm>0
    if n=='skel': bad[176:300,:126]=True                                 # no barrel or chest into the gaps
    for d in [v for k_ in (60,80,46,100,34,120,140,24,160,16,180,70,90,52,40,110,28,130) for v in(k_,-k_)]:
        src=np.roll(im,d,1); sb=np.roll(bad,d,1).copy(); 
        if d>0: sb[:,:d]=True
        else: sb[:,d:]=True
        ys,xs=np.mgrid[0:h,0:w]; vy=t+(b-t)*.56; lim=(r-l)/2*np.where(ys>vy,(ys-vy)/(b-vy),(vy-ys)/(vy-t)); sx=xs-d
        sb|=np.abs(sx-(l+r)/2)>lim-6
        u=todo&~sb; bgd[u]=src[u]; todo&=~u
    if todo[b-6:].any(): 
        tt=todo.copy(); tt[:b-6]=False; bgd=cv2.inpaint(bgd,tt.astype(np.uint8),3,cv2.INPAINT_TELEA)
    bgd[t+2:b-2,l+3:r-3]=(bgd[t+2:b-2,l+3:r-3]*.0).astype(np.uint8)
    x0,y0,ww,hh=bx
    lu=bgd.max(2).astype(np.float32); lu=cv2.GaussianBlur(np.minimum(lu,150),(0,0),26); hot=np.clip((bgd.max(2).astype(np.float32)-170)/50,0,1)*(bgd[...,2]>bgd[...,0].astype(int)+60)
    fl=(np.clip(62/(lu+18),.55,1.9)**.55)[...,None]; bgd=np.clip(bgd*(fl*(1-hot[...,None])+hot[...,None]),0,255).astype(np.uint8)
    for fx,fy,fw in FLAMES.get(n,()): bgd=noflame(bgd,fx,fy,fw,2.35)
    jpg(n,pal(bgd,128)); jpg('m_'+n,pal(mon[y0:y0+hh,x0:x0+ww],96)); geo[n]=dict(d=D[n],m=bx,foot=foot)
    big.append(np.vstack([bgd,np.where(fg[...,None]>0,im,np.uint8([90,0,90]))]))
with open(ROOT+'/src/Geo.inc','w') as fo:
    for n in ['orc','dragon','orb','skel','slime','behold','gold','water']:
        q=geo[n]; fo.write('{"%s", {%d, %d, %d, %d}, {%d, %d, %d, %d}, %d},\n'%((n,)+tuple(q['d'])+tuple(q['m'])+(q['foot'],)))
cv2.imwrite('/tmp/rooms.png',np.hstack(big))
# logo: cut along its stone rim (dark doorway / wall behind), small
L=sp[225:672,212:1460]; m=np.full(L.shape[:2],cv2.GC_PR_FGD,np.uint8)
poly=np.array([[245,410],[408,308],[470,362],[600,335],[740,300],[838,232],[945,300],[975,305],[1110,330],[1185,342],[1285,335],[1330,350],[1445,400],[1415,480],[1455,610],[1385,668],[1240,610],[1040,540],[975,582],[905,535],[760,535],[720,562],[520,605],[475,580],[325,665],[215,592],[265,500]])-[212,225]
m[:]=0; cv2.fillPoly(m,[poly],1); 
S=(184,round(184*L.shape[0]/L.shape[1])); l=cv2.resize(L,S,interpolation=cv2.INTER_AREA); a=(cv2.resize(m.astype(np.float32),S,interpolation=cv2.INTER_AREA)>.5).astype(np.uint8)*255
jpg('logo',pal(np.dstack([l,a]),96))
sq=cv2.resize(sp,(640,360),interpolation=cv2.INTER_AREA)
for q in SPLASHF: sq=noflame(sq,*q)
jpg('splash',pal(sq,160)); os.remove(OUT+'logo.png')
# stone for the frame: the wall of the splash, calm and dark
w=cv2.resize(sp[640:900,560:1100],None,fx=.5,fy=.5,interpolation=cv2.INTER_AREA)
rng=np.random.default_rng(3)
H,W=400,640; n=np.zeros((H,W),np.float32)
for q,g in((4,.5),(12,.6),(40,.8)): n+=g*cv2.resize(rng.random((H//q+2,W//q+2)).astype(np.float32),(W,H),interpolation=cv2.INTER_CUBIC)
n=(n-n.mean())/n.std(); b=np.ones((H,W),np.float32); bh=40
idx=np.zeros((H,W),int)
for r in range(H//bh+1):
    x=-int(rng.integers(10,60))
    while x<W:
        bw=int(rng.integers(62,104)); t=.86+.28*rng.random(); y0=r*bh
        x0,x1=max(0,x),min(W,x+bw)
        if x1>0:
            c=b[y0:y0+bh,x0:x1]; c*=t; c[:2]*=1.45; c[-2:]*=.6; c[-1:]*=.4
            if x>=0: c[:,:2]*=1.25; 
            c[:,-2:]*=.6; c[:,-1:]*=.4
        x+=bw
v=np.clip(74*b*(1+.17*n),12,190); st=np.dstack([v*1.16,v*1.0,v*.98]).astype(np.uint8)
#jpg('stone',pal(st,32))
# items
def crop(n,i,x,y,w,h,W): jpg(n,pal(cv2.resize(i[y:y+h,x:x+w],(W,round(W*h/w)),interpolation=cv2.INTER_AREA),64))
#crop('i_torch',sp,40,330,125,125*30//52+0 if 0 else 72*125//125*2,52)
#crop('i_skull',sp,1405,705,150,140,52)
#crop('i_orb',s,930,160,66,62,52)
#crop('i_chest',s,900,668,122,115,52)
orb=s[162:234,926:1002]; g=cv2.resize(orb,(76,72)); jpg('orbbig',g)
# the panel (tools/art/panel.png), its two torches put out as well
pn=cv2.imread(A+'panel.png')
for x in(59,1219): pn=noflame(pn,x,127,62,1.35)
cv2.imwrite(OUT+'main.png',pn,[cv2.IMWRITE_PNG_COMPRESSION,9])
# the knobs: tools/knobs.py
import knobs; knobs.make()
# the pixel font, four sizes, as cover: glyph sheets (ASCII 32..126) and their widths
from PIL import Image,ImageDraw,ImageFont
import io
from fontTools.ttLib import TTFont
def font(name,src,size):
    t=TTFont(src); t.flavor=None; b=io.BytesIO(); t.save(b); b.seek(0); f=ImageFont.truetype(b,size); H=size+6; W=[]; x=0; im=Image.new('L',(95*size,H),0); d=ImageDraw.Draw(im); d.fontmode='L'
    for c in range(32,127): d.text((x,H-6),chr(c),font=f,fill=255,anchor='ls'); w=int(round(f.getlength(chr(c)))); W.append((x,w)); x+=w+4
    a=np.array(im)[:,:x]; cv2.imwrite(OUT+name+'.png',a)
    return W
with open(ROOT+'/src/Fonts.inc','w') as fo:
    for n,z in(('small',16),('mid',20),('big',40),('name',18)):
        w=font('font_'+n,ROOT+'/fonts/jersey-10-latin-400-normal.woff2',z); fo.write('static const short kF_%s[95][2] = {%s};\n'%(n,', '.join('{%d, %d}'%q for q in w)))
