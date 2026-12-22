"""GARGOYLE: the knobs, pixel art: a stone ring that turns with its bright marker, in the middle what lives in the room, upright.
Called by make_art.py -> res/art/knob*.png (a row for each room: orc dragon shrine skeleton slime beholder treasure octopus, OMEN I..IV, MASTER)
and emblem*.png."""
import cv2,numpy as np,os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT=ROOT+'/res/art/'
B4=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16.-.47
hx=lambda s:np.array([int(s[i:i+2],16) for i in(4,2,0)],float)
RAMP=[ # the ring's stone, dark to light; the marker
 (['16161a','2a2a34','45434f','656170','8f8a98','c0bcc6'],'ffc23a'),(['1c0c0a','3c1812','66281a','943e22','c4622e','f0a058'],'ffe08a'),(['0c1424','1a2844','2c4470','4468a0','749cd0','b4d8f8'],'ffffff'),(['1a1610','34301f','585038','807658','b0a684','e4dcc0'],'ff6a3a'),
 (['0c180a','1c3414','30561e','4e802a','80b440','c4ec80'],'fff27a'),(['160e24','2c1c48','483070','6c4c9c','9c7ccc','d4bcf4'],'ffcc3a'),(['241204','4c2808','7c460c','b06c14','e0a02c','ffdc70'],'ffffff'),(['06181e','0e3440','185664','28808c','54b0b4','a8e4dc'],'ff8a4a'),
 (['1c0c24','3a1a4c','60307c','8c50ac','c084dc','f0c8ff'],'ffffff'),(['08200e','144220','246c38','409a54','78cc84','c4f4c4'],'ffffff'),(['241806','4a340c','7a5814','ac8424','dcb850','fcec a8'.replace(' ','')],'ffffff'),(['0a1a28','183450','2c5880','4a86b4','84b8e0','ccecff'],'ffffff'),(['16161a','2a2a34','45434f','656170','8f8a98','c0bcc6'],'ffc23a')]
def body(N,v,k):
    """the ring at value v, on a grid of N"""
    ramp,mk=RAMP[k]; t=np.array([hx(c) for c in ramp]); mk=hx(mk); H=N/2.; yy,xx=np.mgrid[0:N,0:N]; X=(xx-H+.5)/(H-.4); Y=(yy-H+.5)/(H-.4); r=np.hypot(X,Y); a=np.deg2rad(-135+270*v-90); th=np.arctan2(Y,X)
    u=np.cos(a)*X+np.sin(a)*Y; w=-np.sin(a)*X+np.cos(a)*Y; m=r<=1; ri=.64; mid=np.clip((r-(1+ri)/2)/((1-ri)/2)+.55,-1,1)
    nx,ny=X/np.maximum(r,.01)*mid,Y/np.maximum(r,.01)*mid; l=np.clip(.40-.40*nx*.75-.46*ny+.08*(1-mid*mid),0,1)           # a round ring, light from above left
    g=(np.cos((th-a)*12)<-.80)&(r>.86); l=np.where(g,.08,l)
    c=t[np.clip(np.floor(l*5+.5+B4[yy%4,xx%4]*.55),0,5).astype(int)]
    inn=r<ri; c[inn]=np.where((Y+X*.4)[inn][:,None]<-.38,hx('050507'),hx('0d0c12')); c[(np.abs(r-ri)<.62/H)]=hx('040405'); lo=(np.abs(r-ri-.9/H)<.5/H)&(Y+X*.5>.25); c[lo]=t[4]
    px=1/H; hw=max(1.55*px,.085)                                         # the marker: from the ring's inside to its edge, dark on both sides
    c[(u>ri-1.5*px)&(np.abs(w)<hw+1.15*px)&m]=hx('050507'); p=(u>ri-.8*px)&(np.abs(w)<hw)&(r<.985); c[p]=mk; c[p&(u>.90)]=hx('ffffff')
    pd=np.pad(m,1); e=m&~(pd[:-2,1:-1]&pd[2:,1:-1]&pd[1:-1,:-2]&pd[1:-1,2:]); c[e&~p]=hx('060508')
    o=np.zeros((N,N,4),np.uint8); o[...,:3]=np.clip(c,0,255); o[...,3]=m*255; return np.repeat(np.repeat(o,2,0),2,1)
M=None
def pic(k,S):
    """what sits in the middle, S x S: cut from tools/art/main.png"""
    global M
    if M is None: M=cv2.imread(ROOT+'/tools/art/main.png')
    box={0:(452,86,112),1:(958,462,112),2:(1500,502,94),3:(1996,464,92),4:(494,984,160),5:(996,962,134),7:(1955,968,114),12:(762,66,214)}
    if k==6:                                                             # a gold coin with a crown
        n=S//2; H=n/2.; yy,xx=np.mgrid[0:n,0:n]; X=(xx-H+.5)/H; Y=(yy-H+.5)/H; r=np.hypot(X,Y); t=np.array([hx(c) for c in ['3a1c04','7a440a','c07c14','eeb42c','ffdc5c','fff6c0']]); l=np.where(r>.78,.55-.5*(X+Y)*.6,.56-.16*(X+Y)); l=np.where(np.abs(r-.76)<.09,.20,l); c=t[np.clip(np.floor(l*5+.5+B4[yy%4,xx%4]*.5),0,5).astype(int)]
        cr=(np.abs(X)<.46)&(Y>-.05)&(Y<.36)|(np.abs(X)<.09)&(Y>-.42)&(Y<0)|(np.abs(np.abs(X)-.38)<.09)&(Y>-.30)&(Y<0)|(np.abs(np.abs(X)-.19)<.10)&(Y>-.14)&(Y<0); c[cr]=t[1]; c[cr&(np.abs(Y-.20)<.06)]=t[4]
        o=np.zeros((n,n,4),np.uint8); o[...,:3]=c; o[...,3]=(r<.98)*255; return np.repeat(np.repeat(o,2,0),2,1)
    x,y,s=box[2 if 8<=k<=11 else k]; im=M[y:y+s,x:x+s]; im=cv2.resize(im,(S,S),interpolation=cv2.INTER_AREA).astype(np.float32)
    bl=cv2.GaussianBlur(im,(0,0),.9); im=np.clip(im+(im-bl)*.55,0,255)
    if 8<=k<=11: l=im.max(2,keepdims=True)/255; w=im.min(2,keepdims=True)/255; tn=np.array([[1.25,.55,1.0],[.55,1.2,.40],[.30,.85,1.3],[1.35,.95,.50]][k-8]); im=np.clip(255*(w+(l-w)*tn),0,255)
    lum=im.max(2); a=np.clip((lum-{0:52,12:70,4:60}.get(k,38))/26,0,1); yy,xx=np.mgrid[0:S,0:S]; r=np.hypot(xx-S/2+.5,yy-S/2+.5)/(S/2); a*=np.clip((1.0-r)*S/5,0,1)
    if k==12:                                                            # the G alone, without its neighbour
        n,lb,st,_=cv2.connectedComponentsWithStats((a>.75).astype(np.uint8),connectivity=4); a=a*cv2.dilate((lb==1+st[1:,4].argmax()).astype(np.uint8),np.ones((3,3),np.uint8))
    im=np.round(im/20)*20; return np.dstack([np.clip(im,0,255).astype(np.uint8),(a*255).astype(np.uint8)])
def make():
    for name,N,S in(('',28,34),('_big',46,58)):
        cv2.imwrite(OUT+'knob%s.png'%name,np.vstack([np.hstack([body(N,f/48,k) for f in range(49)]) for k in(range(13))]),[cv2.IMWRITE_PNG_COMPRESSION,9])
        cv2.imwrite(OUT+'emblem%s.png'%name,np.hstack([pic(k,S) for k in range(13)]),[cv2.IMWRITE_PNG_COMPRESSION,9])
if __name__=='__main__':
    make(); rows=[]
    for name,N,S in(('',28,34),('_big',46,58)):
        z=cv2.imread(OUT+'knob%s.png'%name,-1); e=cv2.imread(OUT+'emblem%s.png'%name,-1); D=2*N; o=np.full((D+12,13*(D+8),3),14,np.float32)
        for k in range(13):
            for im,q in((z[k*D:(k+1)*D,[8,20,30,42][k%4]*D:([8,20,30,42][k%4]+1)*D],D),(e[:,k*S:(k+1)*S],S)):
                x=k*(D+8)+4+(D-q)//2; y=6+(D-q)//2; a=im[...,3:]/255.; o[y:y+q,x:x+q]=o[y:y+q,x:x+q]*(1-a)+im[...,:3]*a
        f=1560/o.shape[1]; o=np.vstack([o[:,:7*(D+8)],o[:,-7*(D+8):]]); rows.append(cv2.resize(o,None,fx=1540/o.shape[1],fy=1540/o.shape[1],interpolation=cv2.INTER_NEAREST))
    cv2.imwrite('/tmp/kn/new.png',np.clip(np.vstack(rows),0,255).astype(np.uint8))
