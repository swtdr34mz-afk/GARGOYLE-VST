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
jpg('splash',pal(cv2.resize(sp,(640,360),interpolation=cv2.INTER_AREA),160)); os.remove(OUT+'logo.png')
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
# the knobs: black turned metal, its fine rings, a white mark; the light stays where it is while the cap and its wear turn
def knobs(name,R,V,NFR,cols):
    S=3; N=R*S; yy,xx=np.mgrid[0:N,0:N].astype(np.float32); c=N/2-.5; X=(xx-c)/(N/2); Y=(yy-c)/(N/2); r=np.hypot(X,Y); th=np.arctan2(Y,X); sheet=[]
    for v in range(V):
        g=np.random.default_rng(60+v); no=np.zeros_like(r)
        for q,a_ in((3,.5),(8,.8),(26,.8)): no+=a_*cv2.resize(g.standard_normal((N//q+2,)*2).astype(np.float32),(N,N),interpolation=cv2.INTER_CUBIC)
        ring=g.standard_normal(400).astype(np.float32); row=[]; tilt=(g.random()-.5)*.12
        for f in range(NFR):
            ang=np.deg2rad(-135+270*f/(NFR-1)-90); co,si=np.cos(-ang),np.sin(-ang); rx=co*X-si*Y; ry=si*X+co*Y
            nr=cv2.warpAffine(no,cv2.getRotationMatrix2D((c,c),-np.rad2deg(ang),1),(N,N),borderMode=cv2.BORDER_REFLECT)
            a1=np.cos(2*(th-.85-tilt))*.5+.5; a2=np.cos(2*(th+2.2+tilt))*.5+.5; an=a1**7*.95+a2**9*.35                    # turned metal: two fans of light
            fine=ring[np.clip((r*150).astype(int),0,399)]*.05
            face=.13+.50*an+fine*(.4+an)+nr*.022
            col=face[...,None]*np.array([1.06,1.0,.97])
            sk=(.17+.5*np.clip(-(X*.6+Y*.8)/np.maximum(r,.01),0,1)**1.5+.10*np.clip((X*.6+Y*.8)/np.maximum(r,.01),0,1))*(1+.45*np.sign(np.cos((th-ang)*30))*.6)   # the knurled skirt
            col=np.where((r>.76)[...,None],(sk[...,None]*np.array([.72,.68,.68])),col)
            col*=(1-.75*np.clip(1-np.abs(r-.765)/.03,0,1))[...,None]; col+=(np.clip(1-np.abs(r-.735)/.02,0,1)*.28*np.clip(-(X*.6+Y*.8)/np.maximum(r,.01),0,1))[...,None]
            wear=np.clip(nr*.6-.55,0,1)*(np.abs(r-.72)<.09); col=col+wear[...,None]*.28
            pt=(rx>.30)&(rx<.71)&(np.abs(ry)<.062+.012*(R<60)); col=np.where(pt[...,None],np.array([.93,.96,.98])*(1-.12*np.clip(nr,0,1))[...,None],col); hol=(rx>.27)&(rx<.74)&(np.abs(ry)<.10+.012*(R<60))&~pt; col=np.where(hol[...,None],col*.35,col)
            im=cv2.resize(np.clip(col*255,0,255).astype(np.uint8),(R,R),interpolation=cv2.INTER_AREA); al=cv2.resize(np.clip((.985-r)*50,0,1).astype(np.float32),(R,R),interpolation=cv2.INTER_AREA)
            row.append(np.dstack([im,(al*255).astype(np.uint8)]))
        sheet.append(np.hstack(row))
    z=np.vstack(sheet); q=pal(z,cols); q[...,3]=z[...,3]; cv2.imwrite(OUT+name+'.png',q,[cv2.IMWRITE_PNG_COMPRESSION,9]); return z
z=knobs('knob',52,4,49,48); knobs('knob_big',88,1,49,64); cv2.imwrite('/tmp/k.png',cv2.resize(z[:,:52*10],None,fx=2.4,fy=2.4))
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
    for n,z in(('small',15),('mid',20),('big',40),('name',18)):
        w=font('font_'+n,ROOT+'/fonts/jersey-10-latin-400-normal.woff2',z); fo.write('static const short kF_%s[95][2] = {%s};\n'%(n,', '.join('{%d, %d}'%q for q in w)))
