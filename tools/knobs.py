"""GARGOYLE: the pixel-art knobs. Drawn on a grid of 28, few colours, a dark outline, ordered dither; shown twice as large."""
import numpy as np
N=28
B4=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16.-.47
hx=lambda s:np.array([int(s[i:i+2],16) for i in(4,2,0)],float)      # -> BGR
R=dict(stone=['17151d','2c2a38','454357','636178','8c8aa0','b9b7c6'],gold=['2a1406','6b3408','a85c10','dc9420','fcca48','fff2a8'],wood=['1e0e08','43220f','6b3a18','8f5526','b87a3a','dba860'],iron=['14141c','2a2c3a','484c60','70768e','a0a8bc','dce4ee'],
       plum=['120e1c','241c3a','3a2f5c','564a84','7d72b0','b4acd8'],blue=['040a24','0a2468','1450b4','2890ec','74d0ff','e8fcff'],red=['240408','5c0a10','a01818','dc3820','ff7c40','ffd8a0'],green=['04180c','0c4018','1c7424','44ac30','90e050','e4ffb0'],violet=['14062c','381068','6c24ac','a84ce4','d890ff','f8e4ff'],amber=['2a1000','703000','b85c00','f09010','ffc850','fff4c0'])
R={k:np.array([hx(c) for c in v]) for k,v in R.items()}
yy,xx=np.mgrid[0:N,0:N]; X=(xx-N/2+.5); Y=(yy-N/2+.5); r=np.hypot(X,Y); th=np.arctan2(Y,X)
def ramp(name,v,d=.9):      # v 0..1 -> a colour of the ramp, dithered
    t=R[name]; i=np.clip(np.floor(v*(len(t)-1)+.5+B4[yy%4,xx%4]*d),0,len(t)-1).astype(int); return t[i]
def out(c,a,name,i=0): o=np.zeros((N,N,4),np.uint8); c=c.copy(); return c,a
def lit(nx,ny,nz): return np.clip((-nx*.55-ny*.65+nz*.53),0,1)
def dome(rad,h=1.): q=np.clip(r/rad,0,1); nz=np.sqrt(np.clip(1-q*q*h,0,1)); return lit(X/rad*h**.5,Y/rad*h**.5,nz)
def rot(a): c,s=np.cos(a),np.sin(a); return c*X+s*Y,-s*X+c*Y
def ang(v): return np.deg2rad(-135+270*v-90)
rng=np.random.default_rng(4); nz=rng.random((64,64))
def noise(u,v): return nz[(np.floor(u).astype(int))%64,(np.floor(v).astype(int))%64]
def fin(c,m): o=np.zeros((N,N,4),np.uint8); o[...,:3]=np.clip(c,0,255); o[...,3]=m*255; return o
def edge(c,m,col='07060a'):
    p=np.pad(m,1); e=m&~(p[:-2,1:-1]&p[2:,1:-1]&p[1:-1,:-2]&p[1:-1,2:]); c[e]=hx(col); return c
def stone(v,g='gold'):
    a=ang(v); u,w=rot(a); m=r<13.6; bev=lit(X/13.6,Y/13.6,.35)
    l=np.where(r>9.6,.12+.75*bev,.42+.10*(noise(u/2+20,w/2+20)-.5)*2-.10*(Y/10)); l=np.where((np.abs(r-9.6)<.7),.10,l)
    cr=(np.abs(w-1.5-np.sin(u*.9)*1.4)<.55)&(u<-1)&(r<9); l=np.where(cr,.12,l); c=ramp('stone',l)
    n=(np.cos((th-a)*8)>.90)&(r>10.6)&(r<12.8); c[n]=R['stone'][0]
    p=(u>2.2)&(u<12.2)&(np.abs(w)<1.7); c[(u>1.2)&(u<13)&(np.abs(w)<2.7)&(r<13)]=R['stone'][0]; c[p]=ramp(g,np.where(w*np.cos(a)-0*u<0,.82,.62),0)[p]; c[(u>10)&p]=R[g][5]
    return fin(edge(c,m),m)
def shield(v,g='gold'):
    a=ang(v); u,w=rot(a); m=r<13.6
    pl=np.floor((w+14)/4.6); l=.50+.16*(pl%2)+.12*(noise(u/3+9,pl+3)-.5)-.012*(X+Y)*1.6; l=np.where(np.abs((w+14)%4.6-.2)<.55,.10,l); c=ramp('wood',l)
    rim=r>10.6; c[rim]=ramp('iron',.10+.85*lit(X/13.6,Y/13.6,.30))[rim]; c[np.abs(r-10.6)<.55]=R['iron'][0]
    st=(np.cos((th-a)*8)>.93)&rim&(r>11.2)&(r<13); c[st]=R['iron'][5]
    q=(u>4)&(u<10.6)&(np.abs(w)<2.0-(u-4)*.0); c[(u>3)&(u<11)&(np.abs(w)<2.8)]=R['wood'][0]; c[q]=ramp(g,np.where(np.abs(w)<.8,.95,.72),0)[q]
    b=r<4.4; q=dome(4.6); c[b]=ramp('iron',.15+.95*q)[b]; c[np.abs(r-4.7)<.6]=R['iron'][0]
    return fin(edge(c,m),m)
def coin(v,g='gold'):
    a=ang(v); u,w=rot(a); m=r<13.6; l=np.where(r>10.4,.18+.85*lit(X/13.6,Y/13.6,.32),.60-.018*(X+Y)); l=np.where(np.abs(r-10.4)<.6,.22,l)
    l=np.where((np.cos((th-a)*20)>.55)&(r>12.2),l-.3,l); c=ramp(g,l)
    # a skull looks out of it, upright; an arrow runs round it
    pic=[".XXXXXXX.","XXXXXXXXX","XXXXXXXXX","X...X...X","X...X...X","XX.XXX.XX",".XXX.XXX.","..XXXXX..","..X.X.X.."]
    for j,q in enumerate(pic):
        for i,ch in enumerate(q):
            y_,x_=j+10,i+9
            c[y_,x_]=R[g][0] if ch=='.' and not(i in(0,8) and j in(0,6)) and j<8 and not(j==7 and i in(0,1,7,8)) else c[y_,x_] if ch=='.' else R[g][5 if (i+j)<9 else 4]
    p=(u>7.4)&(u<12.6)&(np.abs(w)<(12.9-u)*.55+.3); c[(u>6.6)&(np.abs(w)<(13.4-u)*.62+1.1)&(r<13)]=R[g][0]; c[p]=hx('ffffff')
    return fin(edge(c,m),m)
def ball(v,g='blue'):
    a=ang(v); u,w=rot(a); m=r<13.6; rim=r>10.6; q=dome(10.6); d=np.hypot(X-np.cos(a)*6.6,Y-np.sin(a)*6.6)
    l=.10+.38*q+.95*np.exp(-(d/3.6)**2)+.20*np.exp(-(np.hypot(X+4,Y+4.6)/1.6)**2)*2; c=ramp(g,np.clip(l,0,1)); c[d<1.6]=hx('ffffff')
    c[rim]=ramp('iron',.08+.70*lit(X/13.6,Y/13.6,.30))[rim]; c[np.abs(r-10.6)<.55]=R['iron'][0]
    cl=(np.cos((th+np.pi/4)*4)>.86)&(r>8.8)&(r<13.4); c[(np.cos((th+np.pi/4)*4)>.72)&(r>8.0)&(r<13.4)]=R['iron'][0]; c[cl]=ramp('gold',.25+.75*lit(X/13.6,Y/13.6,.4))[cl]
    return fin(edge(c,m),m)
def cart(v,g='red'):
    a=ang(v); u,w=rot(a); m=r<13.6; sk=r>10.4; c=ramp('plum',np.where(sk,.08+.62*lit(X/13.6,Y/13.6,.25),.50-.022*(X+Y)),.5)
    n=(np.cos((th-a)*12)>.2)&(r>11.4); c[n]=R['plum'][0]; c[np.abs(r-10.4)<.6]=R['plum'][0]; hi=(np.abs(r-9.0)<.6)&(X+Y<-3); c[hi]=R['plum'][5]
    b=(np.abs(w)<2.4)&(u>-7)&(u<10); c[(np.abs(w)<3.4)&(u>-8)&(u<10)]=R['plum'][0]; c[b]=ramp('plum',np.where(w*np.cos(a)+u*np.sin(a)*0<0,.78,.56),0)[b]; p=(np.abs(w)<1.5)&(u>3)&(u<9.4); c[p]=R[g][4]; c[p&(u>8)]=hx('ffffff')
    return fin(edge(c,m),m)
ALL=[('1  STONE DIAL',stone,'gold'),('2  ORC SHIELD',shield,'gold'),('3  SKULL COIN',coin,'gold'),('4  CRYSTAL BALL',ball,'blue'),('5  CARTRIDGE',cart,'red')]
if __name__=='__main__':
    import cv2
    M=cv2.imread('/tmp/shots/main.png'); cells=[0,3,6,2,7]; ac=['amber','gold','gold','blue','blue']; vals=[.18,.42,.66,.92]
    F=cv2.imread('res/art/font_big.png',0); import re; W=[tuple(map(int,p)) for p in re.findall(r'\{(\d+), (\d+)\}',re.search(r'kF_big.*?;',open('src/Fonts.inc').read(),re.S)[0])]
    def text(im,t,x,y,col):
        for ch in t: X0,w=W[ord(ch)-32]; g=F[:,X0:X0+w+1]; s=im[y:y+g.shape[0],x:x+g.shape[1]]; k=(g/255.)[:s.shape[0],:s.shape[1],None]; s[:]=(s*(1-k)+np.array(col)*k); x+=w
    out=np.full((2*660+10,3*500+10,3),16,np.uint8)
    for i,(n,f,g) in enumerate(ALL):
        k=cells[i]; cx,cy=157+(k%4)*248,172+(k//4)*289; C=M[cy:cy+288,cx:cx+244].copy()
        for j,v in enumerate(vals):
            x=11+j*57+28; y=186+46; C[y-31:y+31,x-28:x+28]=(13,11,11)
            for q in range(13):                                           # the value: blocks, as a game's energy bar
                aa=ang(q/12); on=q/12<=v+.01; px,py=int(round((x+np.cos(aa)*28.5)/2))*2,int(round((y+np.sin(aa)*28.5)/2))*2; C[py-2:py+2,px-2:px+2]=R[ac[i]][3 if q<9 else 4] if on else hx('2a2832')
            s=np.repeat(np.repeat(f(v,g if i!=3 else 'blue'),2,0),2,1)[4:-4,4:-4]; a=s[...,3:]>0; t=C[y-24:y+24,x-24:x+24]; t[:]=np.where(a,s[...,:3],t)
        C=np.repeat(np.repeat(C,2,0),2,1); ox=10+(i%3)*500; oy=10+(i//3)*650; out[oy+48:oy+48+576,ox:ox+488]=C; text(out,n,ox+10,oy,(170,226,255))
    ox,oy=1010,660; text(out,'CLOSE UP',ox+10,oy,(170,226,255))
    for i,(n,f,g) in enumerate(ALL):
        s=np.repeat(np.repeat(f(.72,g),7,0),7,1); a=s[...,3:]>0; x=ox+20+(i%2)*236; y=oy+44+(i//2)*200; t=out[y:y+196,x:x+196]; t[:]=np.where(a,s[...,:3],t); text(out,n[0],x-8,y-4,(120,180,255))
    cv2.imwrite('/tmp/kn/knobs.png',out)
