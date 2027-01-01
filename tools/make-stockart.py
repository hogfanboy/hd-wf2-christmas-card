# The pictures of the stocks screens (bear, rocket, coaster car, coins, bed, racket): worked out LED by LED from overlapping balls
# with a depth, lit from the top left, six tones each, and written for the card and the app.
#   python3 tools/make-stockart.py [preview.png]      (needs numpy; the preview needs Pillow)
# -> firmware/pocket_jumbotron/stk_art.h and web/app/9-stockart.js. One palette for all of them (63 colors); a byte = how many
# LEDs in a row (top 2 bits, 1-4) have color 1-63, 0 = see-through.
import math, os, sys, base64
import numpy as np
L=np.array([-.45,-.72,.55]); L/=np.linalg.norm(L)
hx=lambda s:[tuple(int(c[i:i+2],16) for i in (0,2,4)) for c in s.split()]
RAMP={}
def ball(r,x,y,z,rx,ry,rz=None,rot=0,tag=None,cut=None): return dict(r=r,c=(x,y,z),q=(rx,ry,rz or min(rx,ry)),a=np.radians(rot),tag=tag,cut=cut)
def tri(r,pts,z,bulge=1.0,tag=None): return dict(r=r,pts=np.array(pts,float),z=z,b=bulge,tag=tag)
def chain(r,pts,z,r0,r1,n=9,tag='chain'):
    P=np.array(pts,float); t=np.linspace(0,len(P)-1,n); o=[]
    for k in t:
        i=min(int(k),len(P)-2); f=k-i; x,y=P[i]*(1-f)+P[i+1]*f; q=r0+(r1-r0)*k/(len(P)-1); o.append(ball(r,x,y,z,q,q,tag=tag))
    return o
def render(parts,w,h,ox,oy,s=1.0,paint=None,ss=3,gap=1.1,bias=0.0):
    """-> h x w list of colours or None. Parts in body coordinates times s; the origin is at LED ox, oy. paint(x, y, part) -> other ramp or None."""
    out=[[None]*w for _ in range(h)]; own=np.full((h,w),-1); Z=np.full((h,w),-1e9); N=np.zeros((h,w,3))
    flat=[]
    for p in parts: flat+= p if isinstance(p,list) else [p]
    for j in range(h):
        for i in range(w):
            cov={}; best={}
            for b in range(ss):
                for a in range(ss):
                    x=(i+(a+.5)/ss-ox)/s; y=(j+(b+.5)/ss-oy)/s; bz=-1e9; bk=-1; bn=None
                    for k,p in enumerate(flat):
                        if 'pts' in p:
                            P=p['pts']; A,B,C=P; d=(B[0]-A[0])*(C[1]-A[1])-(C[0]-A[0])*(B[1]-A[1])
                            u=((x-A[0])*(C[1]-A[1])-(C[0]-A[0])*(y-A[1]))/d; v=((B[0]-A[0])*(y-A[1])-(x-A[0])*(B[1]-A[1]))/d
                            if u<0 or v<0 or u+v>1: continue
                            g=P.mean(0); z=p['z']; rr=np.abs(P-g).max(0)+.01
                            n=np.array([(x-g[0])/rr[0]*p['b'],(y-g[1])/rr[1]*p['b'],.8])
                        else:
                            cx,cy,cz=p['c']; rx,ry,rz=p['q']; c,t=np.cos(p['a']),np.sin(p['a']); dx,dy=x-cx,y-cy
                            u=(dx*c+dy*t)/rx; v=(-dx*t+dy*c)/ry; q=1-u*u-v*v
                            if q<0 or (p['cut'] and p['cut'](x,y)): continue
                            m=np.sqrt(q); z=cz+rz*m; nx,ny=u/rx,v/ry; n=np.array([nx*c-ny*t,nx*t+ny*c,m/rz])
                        if z>bz: bz,bk,bn=z,k,n/np.linalg.norm(n)
                    if bk>=0:
                        cov.setdefault(bk,[0,0,np.zeros(3)]); e=cov[bk]; e[0]+=1; e[1]+=bz; e[2]+=bn
            tot=sum(e[0] for e in cov.values())
            if tot*2<ss*ss: continue
            k=max(cov,key=lambda q:cov[q][0]); e=cov[k]; own[j,i]=k; Z[j,i]=e[1]/e[0]; N[j,i]=e[2]/np.linalg.norm(e[2])
    tag=lambda k: flat[k]['tag'] or k
    for j in range(h):
        for i in range(w):
            k=own[j,i]
            if k<0: continue
            lam=float(N[j,i]@L); v=(lam+.42)/1.38+bias
            t=int(np.clip(np.floor(v*6),0,5)); spec=lam>.965
            if t==5 and not spec: t=4
            for a,b in ((1,0),(-1,0),(0,1),(0,-1)):       # a darker line where something lies in front
                y,x=j+b,i+a
                if 0<=y<h and 0<=x<w and own[y,x]>=0 and tag(own[y,x])!=tag(k) and Z[y,x]-Z[j,i]>gap: t=max(0,min(t,3)-2); break
            else: t=max(t,1)
            r=flat[k]['r']
            if paint:
                q=paint((i+.5-ox)/s,(j+.5-oy)/s,flat[k])
                if isinstance(q,tuple): r,t=q[0],int(np.clip(q[1]+(t-3)*.5,0,5))
                elif q: r=q
            out[j][i]=RAMP[r][t]
    return out
INK={'k':(0,0,0),'w':(255,255,255),'m':(110,6,30),'M':(70,0,20),'t':(255,104,132),'T':(214,58,92),'b':(84,36,12),'B':(140,66,20),'d':(40,10,24),'D':(60,0,16),
     'y':(255,224,96),'Y':(255,176,24),'c':(255,246,214),'C':(214,176,112),'g':(0,60,66),'G':(0,92,92),'e':(70,160,255),'E':(20,70,190),'p':(255,128,140),'n':(54,26,26),'N':(120,76,72),'r':(140,4,26),'s':(255,232,180),'o':(255,120,16),
     'q':(28,16,28)}
def ink(c,art,x,y):
    for j,r in enumerate(art):
        for i,ch in enumerate(r):
            if ch!='.' and 0<=y+j<len(c) and 0<=x+i<len(c[0]): c[y+j][x+i]=INK[ch]
    return c
RAMP.update({
 'fur': hx('2c0e06 502010 783a1c 9c5428 c07438 e09c58'),
 'furd':hx('200804 361408 4e2210 6c3418 884820 a05c2c'),
 'muz': hx('7c4c2c a87448 d09c68 ecc090 fcdcb0 fff0d4'),
 'white':hx('5a6080 8c94b4 bcc4dc e0e6f4 ffffff ffffff'),
 'rred':hx('500010 8c0018 c8101c f03028 ff6048 ffa080'),
 'car': hx('04205c 0a3c9c 1464dc 2c90ff 68bcff b8e4ff'),
 'gold':hx('6a3c00 a06400 d89000 ffbc10 ffe058 fff8c0'),
 'wood':hx('3c1806 642c0c 8c4414 b4601e d88434 f0ac5c'),
 'quilt':hx('062468 0c409c 1860cc 2c84f0 60acff a8d8ff'),
 'quilty':hx('785000 a87800 d8a010 ffc830 ffe070 fff4b0'),
 'quiltr':hx('600820 941030 c42040 f04058 ff7884 ffb0b0'),
 'pil': hx('6870a0 949cc4 c0c8e4 e4eafa ffffff ffffff'),
})
INK.update({'K':(0,0,0),'W':(255,255,255),'h':(40,16,10),'G':(150,90,10),'u':(255,240,160),'v':(20,10,40),'1':(120,200,255),'2':(30,90,190),'3':(200,240,255),'4':(255,210,40),'5':(200,120,0),'6':(150,10,30),'7':(255,120,130),'8':(90,100,130),'9':(190,200,220)})
def bear(f):
    """runs to the right; f 0 stretched, 1 gathered, 2 stands and growls"""
    b=[0,-1,0][f]
    P=[ball('fur',9,13+b,0,8.2,7.2,6),ball('fur',16,12+b,0,8.5,7,6),ball('fur',20.5,9.6+b,1,7,7.6,6.5),
       ball('fur',1.6,11+b,-2,2,2,2,tag='tail')]
    L=[([(21,16),(26,21),(28,23)],[(17,17),(14,21),(11,23)],[(8,17),(3,21),(1,23)],[(12,17),(16,21),(19,23)]),
       ([(21,16),(20,20),(18,22)],[(23,16),(26,19),(25,22)],[(9,17),(12,20),(14,22)],[(7,17),(6,20),(8,22)]),
       ([(22,16),(22,20),(23,23)],[(18,17),(18,20),(19,23)],[(7,17),(6,20),(7,23)],[(12,17),(12,20),(13,23)])][f]
    P+=[chain('fur',[(x,y+b*(i==0)) for i,(x,y) in enumerate(L[0])],3,3.3,2.2,tag='l0'),chain('furd',L[1],-6,3,2,tag='l1'),chain('fur',L[2],3,3.8,2.2,tag='l2'),chain('furd',L[3],-6,3,2,tag='l3')]
    hy=b+[0,0,-1][f]
    P+=[ball('fur',28,9+hy,6,5.6,5.4,5,tag='head'),ball('fur',24.2,3.4+hy,9,2.6,2.6,2,tag='ear'),ball('fur',31,2.9+hy,4,2.2,2.2,2,tag='ear2'),
        ball('muz',33,10+hy,8,3.6,2.6,3,tag='muz'),ball('muz',31.5,14.6+hy,6,2.8,1.4,2,tag='jaw')]
    c=render(P,37,25,0,0.6)
    Y=hy
    ink(c,['mm','mm'],23,3+Y); ink(c,['m'],31,3+Y)
    ink(c,['KK..','.WK.','.KK.'],27,6+Y)           # the eye, a frown
    ink(c,['KKK','KKK','.K.'],34,7+Y)
    ink(c,['6WKWKW','6666W.','.677..'],30,12+Y)
    return c
def rot(x,y,a,ox,oy): c,s=math.cos(a),math.sin(a); return ox+x*c-y*s,oy+x*s+y*c
def rocket(a=-20,w=40,h=27):
    A=math.radians(a); O=(18.5,14.5); R=lambda x,y: rot(x,y,A,*O)
    def b(r,x,y,z,rx,ry,rz=None,tag=None): X,Y=R(x,y); return ball(r,X,Y,z,rx,ry,rz,a,tag)
    P=[b('white',0,0,0,15,5.4,5.4,'hull'),tri('rred',[R(-9,-2),R(-17,-10),R(-15,-1)],-2,1,'f1'),tri('rred',[R(-5,-2),R(-10,-9),R(-17,-10)],-2,1,'f1'),
       tri('rred',[R(-9,1),R(-18,8),R(-15,1)],6,1,'f2'),tri('rred',[R(-3,2),R(-10,9),R(-18,8)],6,1,'f2'),tri('rred',[R(-3,2),R(-9,1),R(-18,8)],6,1,'f2'),b('wood',-14.5,0,-1,2.2,3.2,3,'noz')]
    def paint(x,y,p):
        if p.get('tag')!='hull': return None
        c,s=math.cos(-A),math.sin(-A); u=(x-O[0])*c-(y-O[1])*s
        if u>8.2: return 'rred'
        if 6.8<u<=8.2 or -9.5<u<-8: return 'car'
    c=render(P,w,h,0,0,paint=paint)
    for u in (-3.6,2.6):
        X,Y=R(u,.3); X,Y=int(round(X)),int(round(Y)); ink(c,['.99.','9312','9112','.22.'],X-2,Y-2)
    return c
def car(a,w=34,h=22):
    A=math.radians(a); O=(16.5,13); R=lambda x,y: rot(x,y,A,*O)
    def b(r,x,y,z,rx,ry,rz=None,tag=None,cut=None): X,Y=R(x,y); return ball(r,X,Y,z,rx,ry,rz,a,tag,cut)
    def loc(x,y): c,s=math.cos(-A),math.sin(-A); dx,dy=x-O[0],y-O[1]; return dx*c-dy*s,dx*s+dy*c
    top=lambda x,y: loc(x,y)[1]< -3.2+max(0,abs(loc(x,y)[0]-1)-8)*-.55
    P=[b('car',x,0,0,4.6,5.2,4,'hull',top) for x in (-10,-7,-3,1,5,8)]+[b('car',11,1,0,4,3.8,3.5,'hull')]
    P+=[b('car',-12.5,-3,1,3.2,4.6,2,'back'),b('white',-9,5.5,5,2.1,2.1,2,'w1'),b('white',8.5,5.5,5,2.1,2.1,2,'w2')]
    def paint(x,y,p):
        if p.get('tag')!='hull': return None
        u,v=loc(x,y)
        if -.2<v<1.4: return 'gold'
    c=render(P,w,h,0,0,paint=paint)
    for u in (-9,8.5):
        X,Y=R(u,5.5); ink(c,['8'],int(X),int(Y))
    X,Y=R(13,.3); ink(c,['uu','uu'],int(X),int(Y)-1)
    return c
def heap(w=64,h=21):
    rnd=np.random.RandomState(5); img=[[None]*w for _ in range(h)]
    cols=hx('7a4600 c07c04 f0a808 ffd028 fff08c')
    def coin(cx,cy):
        for j in range(-2,5):
            for i in range(-5,6):
                top=(i/4.6)**2+(j/2.1)**2<=1; side=(i/4.6)**2+((j-2)/2.1)**2<=1
                if not(top or side): continue
                x,y=cx+i,cy+j
                if 0<=x<w and 0<=y<h:
                    rim=(i/3.2)**2+(j/1.1)**2>1
                    img[y][x]=cols[(1 if i%2 else 0) if not top else (4 if i+j<0 else 3) if rim else (2 if i+j>0 else 1)]
    T=lambda x: 18-16*max(0,1-abs((x-w/2)/(w/2))**2.0)
    pts=[]
    for k,y in enumerate(range(0,h+3,3)):
        for x in range(-4,w+6,8):
            X=x+(k%2)*4+rnd.uniform(-1.2,1.2); Y=y+rnd.uniform(-.7,.7)
            if Y>=T(X)+1: pts.append((Y,X))
    for Y,X in sorted(pts): coin(int(round(X)),int(round(Y)))
    return img
def bedback(w=46,h=26):
    P=[ball('wood',23,13,-4,17,11,3,tag='board'),ball('wood',4.5,5,0,3,3,3,tag='k1'),ball('wood',41.5,5,0,3,3,3,tag='k2'),chain('wood',[(4.5,7),(4.5,26)],0,2.2,2.2,12,tag='p1'),chain('wood',[(41.5,7),(41.5,26)],0,2.2,2.2,12,tag='p2'),
       ball('pil',15,17,4,10,6,5,tag='pil'),ball('pil',31,17,4,10,6,5,tag='pil')]
    def paint(x,y,p):
        if p.get('tag')=='board' and abs(((x-23)/17)**2+((y-13)/11)**2-.72)<.09: return ('wood',5)
    return render(P,w,h,0,0,paint=paint)
def quilt(w=50,h=15):
    c=[[None]*w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            e=min(x,w-1-x)
            if y<12 and e>=(5 if y<1 else 3 if y<3 else 2):
                u=(x-w/2)/(w/2); px,py=int((x+1)//8),int((y-2)//4); gx,gy=(x+1)%8,(y-2)%4
                if y<2: c[y][x]=RAMP['pil'][4 if y==0 else 2]; continue
                r=['quilt','quilty','quiltr'][(px+py)%3]
                v=3.6-abs(u+.25)*2.4+(1 if gx in(1,2) and gy==0 else 0)-(1.4 if gx==7 or gy==3 else 0)
                c[y][x]=RAMP[r][int(np.clip(round(v),0,5))]
    for y in range(10,14):
        for x in range(1,w-1): c[y][x]=RAMP['wood'][[4,3,3,1][y-10]]
    for x0 in (0,w-5):
        for y in range(4,h):
            for x in range(5):
                if y>4 or 0<x<4: c[y][x0+x]=RAMP['wood'][5 if y==4 else [3,5,4,2,1][x]]
    return c
def racket(f):
    c=[[None]*13 for _ in range(17)]
    for y in range(17):
        for x in range(13):
            d=math.hypot((x-6)/5.6,(y-5.5)/5.9)
            if d<=1.02: c[y][x]=(RAMP['rred'][4 if x+y<9 else 3] if d>.74 else (235,240,255) if (x+y)%2 else (70,84,120))
    for y in range(11,17):
        for x in (6,) if y<13 else (5,6,7): c[y][x]=RAMP['wood'][4 if x<7 else 2] if y>=13 else RAMP['rred'][3]
    return c
ART={'BEAR0':bear(0),'BEAR1':bear(1),'ROCKET':rocket(),'CAR':car(0),'CAR_DOWN':car(16),'CAR_UP':car(-14),'HEAP':heap(),'BED':bedback(),'QUILT':quilt(),'RACKET':racket(0)}
def cub(*r): 
    M={'b':'b06028','d':'6a3010','l':'e09048','t':'f8cc98','k':'100804','w':'ffffff','r':'f03040'}
    return [[tuple(int(M[c][i:i+2],16) for i in (0,2,4)) if c!='.' else None for c in l] for l in r]
ART['CUB0']=cub('.bb....bb.','blbbbbbblb','.bllllbbb.','bwkbbwkbbb','bkkttkkbbb','bbtkkttbbb','bbttttttbb','.brkkrtbb.','..bttttb..','.bbbbbbbb.','dbbb..bbbd','.dd....dd.')
ART['CUB1']=cub('.bb....bb.','blbbbbbblb','.bllllbbb.','bwkbbwkbbb','bkkttkkbbb','bbtkkttbbb','bbttttttbb','.brkkrtbb.','..bttttb..','dbbbbbbbbd','..bbbbbb..','...dddd...')

def pack():
    cnt={}
    for c in ART.values():
        for r in c:
            for q in r:
                if q is not None: k=tuple(int(v) for v in q); cnt[k]=cnt.get(k,0)+1
    to={k:k for k in cnt}; live=dict(cnt)
    while len(live)>63:                            # the two closest colors become one, the rarer one goes
        ks=list(live); best=None
        for i,a in enumerate(ks):
            for b in ks[i+1:]:
                d=sum((x-y)**2 for x,y in zip(a,b))*min(live[a],live[b])
                if best is None or d<best[0]: best=(d,a,b)
        _,a,b=best
        if live[a]<live[b]: a,b=b,a
        live[a]+=live.pop(b)
        for k,v in to.items():
            if v==b: to[k]=a
    pal=sorted(live,key=sum); ix={k:pal.index(v)+1 for k,v in to.items()}; out={}
    for n,c in ART.items():
        flat=[0 if q is None else ix[tuple(int(v) for v in q)] for r in c for q in r]; b=[]; i=0
        while i<len(flat):
            k=1
            while k<4 and i+k<len(flat) and flat[i+k]==flat[i]: k+=1
            b.append((k-1)<<6|flat[i]); i+=k
        out[n]=(len(c[0]),len(c),bytes(b))
    return pal,out
if __name__=='__main__':
    root=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); pal,out=pack()
    h=['// Made by tools/make-stockart.py, do not edit: the pictures of the stocks screens (xstocks.ino stkPic).','#pragma once',
       'struct StkPic { uint8_t w, h; const uint8_t *d; };','static const uint32_t STK_PAL[] = {0,'+','.join('0x%02X%02X%02X'%p for p in pal)+'};']
    for n,(w,hh,b) in out.items():
        h+=[f'static const uint8_t STK_{n}_D[] = {{'+','.join(map(str,b))+'};',f'static const StkPic STK_{n} = {{{w}, {hh}, STK_{n}_D}};']
    open(os.path.join(root,'firmware/pocket_jumbotron/stk_art.h'),'w',newline='\n').write('\n'.join(h)+'\n')
    js=['// Made by tools/make-stockart.py, do not edit: the pictures of the stocks screens (the same as the card\'s stk_art.h).',
        "const STK_PAL = '"+''.join('%02X%02X%02X'%p for p in pal)+"', STK_PIC = {"]+[f"  {n}: [{w}, {hh}, '{base64.b64encode(b).decode()}']," for n,(w,hh,b) in out.items()]+['};']
    open(os.path.join(root,'web/app/9-stockart.js'),'w',newline='\n').write('\n'.join(js)+'\n')
    print(len(pal),'colors,',sum(len(b) for _,_,b in out.values())+len(pal)*4,'bytes')
    if len(sys.argv)>1:
        from PIL import Image
        W=sum(w+3 for w,_,_ in out.values()); im=np.zeros((30,W,3),np.uint8)+np.array([20,14,26],np.uint8); x=1
        for w,hh,b in out.values():
            i=0
            for v in b:
                for _ in range((v>>6)+1):
                    if v&63: im[1+i//w,x+i%w]=pal[(v&63)-1]
                    i+=1
            x+=w+3
        Image.fromarray(im).resize((W*5,150),0).save(sys.argv[1])
