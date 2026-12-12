# Reference renderer (Python, slow): what the card's window.ino does each frame. window_pack.py uses its sky model.
import numpy as np, math
from PIL import Image, ImageDraw, ImageFont
import os
Z=np.load(os.environ.get('PJW_SCENE','/tmp/wx2/scene.npz'))
alb=Z['alb']; N=Z['N']; P=Z['P']; T=Z['T']; cov=Z['cov']; wcov=Z['wcov']; scov=Z['scov']
fol=Z['fol']; snowable=Z['snow']; e1=Z['e1']; e2=Z['e2']; PW=Z['PW']; mir=Z['mir']; rdir=Z['rdir']; D=Z['D']
S=Z['S']; LIT=Z['lit']; SM=Z['sm']; G0=float(Z['g0'])
H,W=cov.shape; CAM=np.array([0.,3.2,0.]); UNIT=20.0     # 1 scene unit = 20 m
HFOV=math.radians(64); VFOV=2*math.atan(math.tan(HFOV/2)*H/W)
INTER='/usr/share/fonts/opentype/inter/'
def F(n,s): return ImageFont.truetype(INTER+n,s)
def ss(a,b,x):
    t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
# ---------- sky: single-scattering atmosphere (Nishita) ----------
Re,Ra,Hr,Hm=6360e3,6420e3,7994.,1200.
bR=np.array([5.8e-6,13.5e-6,33.1e-6]); bM=21e-6; gM=0.76; bO=np.array([0.65e-6,1.881e-6,0.085e-6])*1.0
def sphere_t(o,d,R):
    b=np.sum(o*d,-1); c=np.sum(o*o,-1)-R*R; disc=b*b-c
    return -b+np.sqrt(np.maximum(disc,0)),disc
def ozone(h): return np.maximum(0,1-np.abs(h-25e3)/15e3)
def optical(o,d,n=8):
    t1,_=sphere_t(o,d,Ra); ds=t1/n; odR=0; odM=0; odO=0
    for i in range(n):
        p=o+d*((i+0.5)*ds)[...,None]; h=np.maximum(np.linalg.norm(p,axis=-1)-Re,0)
        odR=odR+np.exp(-h/Hr)*ds; odM=odM+np.exp(-h/Hm)*ds; odO=odO+ozone(h)*ds
    return odR,odM,odO
def atmosphere(dirs,sun,I=22.,alt=60.,n=16):
    d=dirs.reshape(-1,3).copy(); d[:,1]=np.maximum(d[:,1],0.0)   # below horizon: look at horizon haze
    d/=np.linalg.norm(d,axis=-1,keepdims=True)
    o=np.array([0,Re+alt,0.])[None].repeat(len(d),0)
    t1,_=sphere_t(o,d,Ra); t1=np.minimum(t1,90e3); ds=t1/n
    mu=d@sun; pR=3/(16*math.pi)*(1+mu*mu)
    pM=3/(8*math.pi)*((1-gM*gM)*(1+mu*mu))/((2+gM*gM)*(1+gM*gM-2*gM*mu)**1.5)
    sR=np.zeros((len(d),3)); sM=np.zeros((len(d),3)); odR=0; odM=0; odO=0
    for i in range(n):
        p=o+d*((i+0.5)*ds)[:,None]; h=np.linalg.norm(p,axis=-1)-Re
        hr=np.exp(-h/Hr)*ds; hm=np.exp(-h/Hm)*ds; odR=odR+hr; odM=odM+hm; odO=odO+ozone(h)*ds
        sd=np.repeat(sun[None],len(d),0)
        # earth shadow on the light path
        b=np.sum(p*sd,-1); c=np.sum(p*p,-1)-Re*Re; blocked=(b<0)&(b*b-c>0)
        lR,lM,lO=optical(p,sd,8)
        tau=bR*(odR+lR)[:,None]+bM*1.1*(odM+lM)[:,None]+bO*(odO+lO)[:,None]
        att=np.exp(-tau)*(~blocked)[:,None]
        sR+=att*hr[:,None]; sM+=att*hm[:,None]
    return (I*(sR*bR*pR[:,None]+sM*bM*pM[:,None])).reshape(dirs.shape)
def sun_trans(sun,alt=60.):
    o=np.array([[0,Re+alt,0.]]); lR,lM,lO=optical(o,sun[None],16)
    b=np.sum(o*sun[None],-1); c=np.sum(o*o,-1)-Re*Re
    if b[0]<0 and b[0]**2-c[0]>0: return np.zeros(3)
    return np.exp(-(bR*lR[0]+bM*1.1*lM[0]+bO*lO[0]))
def twilight(dirs,sun):
    el=math.degrees(math.asin(np.clip(sun[1],-1,1)))
    if el>7 or el<-16: return np.zeros(dirs.shape)
    w=0.05*math.exp(min(el,0)/3.0)*float(ss(7,0,el))
    d=dirs; ve=np.clip(d[...,1],0,1)
    sh=np.array([sun[0],0,sun[2]]); sh/=np.linalg.norm(sh)+1e-9
    dh=d*np.array([1,0,1]); dh=dh/(np.linalg.norm(dh,axis=-1,keepdims=True)+1e-9)
    toward=np.clip(np.sum(dh*sh,-1),0,1)**2
    base=np.array([0.20,0.33,0.85])*(0.7+0.3*ve[...,None]*3)
    glow=np.array([1.0,0.42,0.12])*(toward*np.exp(-ve/0.10))[...,None]*1.6*float(ss(-9,-2,el))
    return w*(base+glow)
# ---------- sun / moon paths (Chicago, mid December) ----------
SEASONS={
 'winter':dict(rise=7+11/60,set=16+22/60,az0=120,az1=240,el=27),
 'spring':dict(rise=6+45/60,set=19+5/60,az0=88,az1=272,el=49,grass=(0.13,0.21,0.06),trees=('spring',)),
 'summer':dict(rise=5+16/60,set=20+29/60,az0=57,az1=303,el=72,grass=(0.09,0.17,0.05)),
 'fall':  dict(rise=7+4/60,set=18+12/60,az0=100,az1=260,el=38,grass=(0.17,0.15,0.06),trees=('fall',)),
}
SEASON=SEASONS['winter']; SEASON_NAME='winter'
def set_season(n):
    global SEASON,SEASON_NAME; SEASON=SEASONS[n]; SEASON_NAME=n
def sun_s(h): return (h-SEASON['rise'])/(SEASON['set']-SEASON['rise'])
def sundir_s(s):
    A=math.radians(SEASON['az0']+(SEASON['az1']-SEASON['az0'])*s); e=math.radians(SEASON['el']*math.sin(math.pi*s)) if -0.5<s<1.5 else math.radians(-27)
    if s<-0.5 or s>1.5: e=math.radians(-27*math.sin(math.pi*min(abs(s+0.5),abs(s-1.5))) - 27) if False else math.radians(-30)
    return np.array([math.cos(A)*math.cos(e),math.sin(e),-math.sin(A)*math.cos(e)])
def sundir(h):
    s=sun_s(h)
    if s<-0.6 or s>1.6:  # deep night: park the sun well below
        return np.array([0,-0.6,0.8])/1.0
    return sundir_s(s)
def moondir(h):
    hh=h if h>12 else h+24             # moon sets over the mountains around 1 AM
    k=(hh-19)/7.0; A=math.radians(283+22*k); e=math.radians(13-14*k)
    return np.array([math.cos(A)*math.cos(e),math.sin(e),-math.sin(A)*math.cos(e)])
# ---------- noise ----------
rng=np.random.RandomState(5); PERM=rng.permutation(4096)
def hsh(ix,iz,seed=0): return PERM[(PERM[(ix+seed*131)&4095]+iz)&4095]/4095.0
def vn(x,z,seed=0):
    ix=np.floor(x).astype(np.int64); iz=np.floor(z).astype(np.int64); fx=x-ix; fz=z-iz
    ux=fx*fx*(3-2*fx); uz=fz*fz*(3-2*fz)
    a=hsh(ix,iz,seed); b=hsh(ix+1,iz,seed); c=hsh(ix,iz+1,seed); d=hsh(ix+1,iz+1,seed)
    return a+(b-a)*ux+(c-a)*uz+(a-b-c+d)*ux*uz
def fbm(x,z,o=5,seed=0):
    s=0; a=0.5; f=1
    for i in range(o): s=s+a*vn(x*f,z*f,seed+i); a*=0.5; f*=2.02
    return s/(1-0.5**o)
CLOUD_Y=75.
def cloud_density(x,z,wx,t):
    ox=wx['wind']*t*0.9; return fbm((x+ox)*0.011,(z+ox*0.3)*0.011,5,20)
def cloud_alpha(n,c): return ss(1-c-0.05,1-c+0.28,n)
def project_dir(d):
    # direction -> pixel (u,v)
    p=math.radians(-1.5); cp,sp=math.cos(p),math.sin(p)
    y=d[...,1]*cp-d[...,2]*sp; z=d[...,1]*sp+d[...,2]*cp; x=d[...,0]
    u=x/z/math.tan(HFOV/2); v=y/z/math.tan(VFOV/2)
    return (u+1)/2*W-0.5,(1-v)/2*H-0.5
# ---------- full sky (atmosphere + sun/moon discs + stars + clouds) ----------
def sky(dirs,ctx,with_clouds=True):
    sun,moon,wx,t=ctx['sun'],ctx['moon'],ctx['wx'],ctx['t']
    col=atmosphere(dirs,sun)
    col=col+atmosphere(dirs,moon,I=22*ctx['moonI'])*0.9 if moon[1]>-0.05 else col
    col=col+np.array([0.0006,0.0009,0.0016])+twilight(dirs,sun)   # airglow floor + multiple-scattered twilight
    d=dirs
    # stars
    el=np.arcsin(np.clip(d[...,1],-1,1)); az=np.arctan2(d[...,0],d[...,2])
    gi=np.floor(az/0.0105).astype(np.int64); gj=np.floor(el/0.0105).astype(np.int64)
    hs=hsh(gi,gj,77); star=np.where(hs>0.975,(hs-0.975)/0.025,0)*ss(0.0,0.08,d[...,1])
    tw=0.6+0.4*np.sin(t*7+hs*500)
    col=col+(star*tw*0.004)[...,None]*np.array([0.9,0.95,1.0])
    # sun disc + bloom
    mu=np.sum(d*sun,-1); st=ctx['sunT']
    col=col+(ss(math.cos(math.radians(1.9)),math.cos(math.radians(1.5)),mu)*60)[...,None]*st*(sun[1]>-0.03)
    # moon disc with phase (waxing gibbous) + glow
    mm=np.sum(d*moon,-1)
    if moon[1]>-0.04:
        disc=ss(math.cos(math.radians(1.5)),math.cos(math.radians(1.1)),mm)
        # phase: darken the left side
        right=np.cross(moon,[0,1,0]); right/=np.linalg.norm(right)+1e-9
        side=np.sum((d-moon[None] if d.ndim==2 else d-moon)*right,-1)/math.radians(1.5)
        disc=disc*ss(-0.55,-0.25,-side)
        col=col+(disc*0.03)[...,None]*np.array([0.95,0.97,1.0])+(np.exp(-(1-mm)*900)*0.004)[...,None]*np.array([0.7,0.8,1.0])
    if not with_clouds or wx['cloud']<=0.01: return col
    up=d[...,1]>0.004
    tt=np.where(up,(CLOUD_Y-CAM[1])/np.maximum(d[...,1],0.004),0)
    cx=d[...,0]*tt; cz=d[...,2]*tt
    n=cloud_density(cx,cz,wx,t)
    a=cloud_alpha(n,wx['cloud'])
    sx,sz=sun[0],sun[2]; ln=math.hypot(sx,sz)+1e-6
    n2=cloud_density(cx+sx/ln*14,cz+sz/ln*14,wx,t)
    selfsh=np.clip(0.65+(n-n2)*3.2,0.12,1.0)
    thick=np.clip((n-(1-wx['cloud']))/0.45,0,1)
    cl_sun=ctx['cloudSunT']*22*0.055
    lit=cl_sun[None]*selfsh[...,None]*(1-0.75*wx['dark'])
    silver=(np.exp(-(1-mu)*18)*(1-thick)*3.0)[...,None]*cl_sun
    amb=ctx['zenith']*2.2*(1-0.6*wx['dark'])
    cc=(lit+silver+amb[None])*(1-0.55*thick[...,None]*wx['dark'])*(1-0.35*wx['dark'])
    if ctx.get('flash',0)>0: cc=cc+ctx['flash']*np.array([0.6,0.65,0.8])*0.8*(0.4+thick[...,None])
    fade=np.exp(-tt/1800.)*up
    a=a*fade
    return col*(1-a[...,None])+cc*a[...,None]
WEATHER={
 'clear':  dict(cloud=0.08,dark=0.0,rain=0,snow=0,fog=0.0,wind=4,mist=0),
 'mist':   dict(cloud=0.10,dark=0.0,rain=0,snow=0,fog=0.0,wind=1,mist=1),
 'partly': dict(cloud=0.42,dark=0.0,rain=0,snow=0,fog=0.0,wind=8,mist=0),
 'cloudy': dict(cloud=0.80,dark=0.35,rain=0,snow=0,fog=0.1,wind=10,mist=0),
 'rain':   dict(cloud=0.97,dark=0.8,rain=1,snow=0,fog=0.35,wind=14,mist=0),
 'storm':  dict(cloud=1.0,dark=1.0,rain=1.4,snow=0,fog=0.4,wind=22,mist=0,storm=1),
 'snow':   dict(cloud=0.95,dark=0.45,rain=0,snow=1,fog=0.45,wind=6,mist=0),
 'fog':    dict(cloud=0.7,dark=0.2,rain=0,snow=0,fog=1.0,wind=1,mist=0.6),
}
def mixwx(a,b,f):
    A,B=WEATHER[a],WEATHER[b]; return {k:A.get(k,0)*(1-f)+B.get(k,0)*f for k in set(A)|set(B)}
# ---------- splat helpers ----------
def splat(img,x,y,col,a):
    x0=int(math.floor(x)); y0=int(math.floor(y)); fx=x-x0; fy=y-y0
    for dx,dy,w in ((0,0,(1-fx)*(1-fy)),(1,0,fx*(1-fy)),(0,1,(1-fx)*fy),(1,1,fx*fy)):
        xx,yy=x0+dx,y0+dy
        if 0<=xx<W and 0<=yy<H: img[yy,xx]=img[yy,xx]*(1-a*w)+np.asarray(col)*a*w
def bilinear(img,u,v):
    u=np.clip(u,0,W-1.001); v=np.clip(v,0,H-1.001); x0=np.floor(u).astype(int); y0=np.floor(v).astype(int); fx=(u-x0)[...,None]; fy=(v-y0)[...,None]
    return (img[y0,x0]*(1-fx)+img[y0,x0+1]*fx)*(1-fy)+(img[y0+1,x0]*(1-fx)+img[y0+1,x0+1]*fx)*fy
VILLAGE=None
def village():
    global VILLAGE
    if VILLAGE is None:
        r=np.random.RandomState(11); L=[]
        # small far-shore lights; positions read from the baked depth near the far shoreline
        for i in range(400):
            u=r.uniform(4,124); v=r.uniform(20,40); j,k=int(v),int(u)
            if cov[j,k]>0.95 and wcov[min(j+1,H-1),k]>0.3 and 60<T[j,k]<110 and fol[j,k]<0.4:
                L.append((u,v+0.3,r.uniform(16.3,17.6),r.uniform(22.5,25.5),r.choice([0,0,1])))
            if len(L)>=13: break
        VILLAGE=L
    return VILLAGE
# ---------- the frame ----------
def render(h,wx,t,temp,label=None,flash=0.0,snowcover=0.0,expo=None,birds=False,ui=True,rs=None):
    rs=rs or np.random.RandomState(int(t*1000)%100000)
    sun=sundir(h); moon=moondir(h)
    ctx=dict(sun=sun,moon=moon,wx=wx,t=t,moonI=2.2e-5 if moon[1]>0 else 0,flash=flash)
    ctx['sunT']=sun_trans(sun); ctx['cloudSunT']=sun_trans(sun,alt=1500.)
    zen=atmosphere(np.array([[0,1,0.],[0.5,0.7,0.5],[-0.5,0.7,0.5],[0,0.6,-0.8]]),sun).mean(0)
    if moon[1]>0: zen=zen+atmosphere(np.array([[0,1,0.]]),moon,I=22*ctx['moonI'])[0]
    ctx['zenith']=zen+np.array([0.0006,0.0009,0.0016])+twilight(np.array([[0,0.7,0.7]]),sun)[0]
    skyimg=sky(D,ctx)
    # ambient: average of upper sky incl. clouds
    amb=skyimg[:20].reshape(-1,3).mean(0)*1.7+ctx['zenith']*0.6
    if flash>0: amb=amb+flash*np.array([0.55,0.6,0.8])*0.6
    # ---- surfaces ----
    s=sun_s(h); sunlitf=np.zeros((H,W))
    if 0<=1:
        i=np.interp(s,S,np.arange(len(S)),left=-1,right=-1)
        if i>=0:
            i0=int(i); i1=min(i0+1,len(S)-1); f=i-i0
            LT=LIT if SEASON_NAME=='winter' else Z['lit_'+SEASON_NAME]
            v=LT[i0]*(1-f)+LT[i1]*f; sunlitf[SM]=v
    # cloud shadows on the ground
    Lx,Ly,Lz=sun
    if Ly>0.01 and wx['cloud']>0.01:
        k=(CLOUD_Y-P[...,1])/Ly; cs=cloud_alpha(cloud_density(P[...,0]+Lx*k,P[...,2]+Lz*k,wx,t),wx['cloud'])
        sunlitf=sunlitf*(1-0.85*cs)
    a=alb.copy()
    if 'grass' in SEASON:
        grass=(fol<0.05)&(cov>0.3)&(alb[...,1]>alb[...,0]*1.25)&(alb[...,1]>alb[...,2]*1.4)
        v=alb[...,1]/0.16
        a[grass]=np.array(SEASON['grass'])*v[grass][:,None]
    if 'trees' in SEASON:
        tr=(fol>0.05)
        clump=fbm(P[...,0]*0.22,P[...,2]*0.22,3,61); hue=fbm(P[...,0]*0.5+7,P[...,2]*0.5,2,62)
        base=alb
        if SEASON['trees'][0]=='fall':
            col_=np.where((hue<0.45)[...,None],np.array([0.42,0.12,0.03]),np.where((hue<0.6)[...,None],np.array([0.46,0.25,0.04]),np.array([0.36,0.30,0.06])))
            k=ss(0.42,0.6,clump)
        else:
            col_=np.array([0.10,0.20,0.05])+0*base; k=ss(0.5,0.65,clump)*0.8
        shade=(alb[...,1]/0.075)[...,None]
        mixc=base*(1-k[...,None])+col_*shade*k[...,None]
        a=np.where(tr[...,None],mixc,a)
    snowamt=np.clip(snowcover,0,1)
    a=a*(1-snowamt*snowable[...,None])+np.array([0.78,0.82,0.88])*(snowamt*snowable)[...,None]
    if wx['rain']>0: a=a*(1-0.25*min(1,wx['rain']))
    ndl=np.sum(N*sun,-1)
    wrap=np.where(fol>0.05,(ndl+0.35)/1.35,ndl)
    diff=np.clip(wrap,0,1)*sunlitf
    sunc=ctx['sunT']*22*0.06
    mdl=np.clip(np.sum(N*moon,-1),0,1)*(moon[1]>0)
    col=a*(sunc[None,None]*diff[...,None]+amb[None,None]*(0.55+0.45*N[...,1])[...,None]*1.0
           +ctx['moonI']*22*0.06*np.array([0.8,0.85,1.0])*mdl[...,None]*60)
    # emissive windows (on at dusk, one goes off at 11:30 PM)
    dusk=ss(0.06,-0.02,sun[1])
    hh=h%24
    on1=dusk*(1-ss(23.4,23.6,hh if hh>12 else hh+24)) if True else 0
    on2=dusk*(1-ss(25.0,25.2,hh if hh>12 else hh+24))*(hh>15 or hh<1.5)
    if hh<6.5 and hh>1.5: on1=on2=0
    if 5.9<hh<7.6: on1=ss(5.9,6.1,hh)*(1-ss(7.4,7.6,hh))
    fl=1+0.04*math.sin(t*13)+0.03*math.sin(t*7.3)
    warm=np.array([1.0,0.52,0.18])
    col=col+warm*((e1*on1+e2*on2)*0.05*fl)[...,None]
    # aerial perspective
    dist=T*UNIT; ext=(bR*1.8+bM*0.5)[None,None]*dist[...,None]*(1+8*wx['fog'])
    hz=sky(np.array([[0.0,0.02,1.0]]),ctx,False)[0]*0.9+amb*0.25
    att=np.exp(-ext)
    col=col*att+hz*(1-att)
    # low morning mist hugging the lake
    if wx.get('mist',0)>0:
        m=0.7*wx['mist']*np.clip(1-(P[...,1]-0)/2.0,0,1)*ss(20,60,T)*(0.6+0.4*fbm(P[...,0]*0.08+t*0.15,P[...,2]*0.08,3,30))
        col=col*(1-m[...,None]*0.8)+hz*1.25*(m[...,None]*0.8)
    # tree sway (sub-pixel shift of foliage pixels with the wind)
    if wx['wind']>2:
        sh=fol*np.sin(t*2.1+np.arange(W)[None,:]*0.35+np.arange(H)[:,None]*0.2)*min(wx['wind'],25)/25*0.6
        xs=np.clip(np.arange(W)[None,:]+sh,0,W-1.001); x0=np.floor(xs).astype(int); fx=(xs-x0)[...,None]
        yy=np.arange(H)[:,None].repeat(W,1)
        moved=col[yy,x0]*(1-fx)+col[yy,np.minimum(x0+1,W-1)]*fx
        col=np.where((fol>0.05)[...,None],moved,col)
    # village lights
    vill=np.zeros((H,W,3))
    for (u,v,on,off,kind) in village():
        tt=hh if hh>12 else hh+24
        if on<tt<off and dusk>0.3:
            c=np.array([1.0,0.62,0.25]) if kind==0 else np.array([1.0,0.8,0.55])
            splat(vill,u,v,c*0.012,1.0)
    col=col+vill
    # compose sky + surface
    img=skyimg*(scov[...,None])+col*(cov[...,None])
    img=img/np.maximum(scov+cov,1e-6)[...,None]
    # chimney smoke
    if True:
        from_u,from_v=project_pt(np.array([6.85,G0+0.85+0.85*0.6+0.5,18.1]))
        r2=np.random.RandomState(3)
        for k in range(40):
            age=((t*0.25+k/40)%1.0)
            x=from_u+age*10*(0.2+wx['wind']/12)+math.sin(age*5+k*1.7)*age*2.0; y=from_v-age*8
            smoke=amb*1.1
            splat(img,x,y,smoke,0.10*(1-age)*(1-0.7*min(1,wx['rain']+wx['snow'])))
    # ---- water: mirror lookup with ripples + rain rings ----
    wm=wcov>0.01
    PWx=PW[...,0]; PWz=PW[...,2]
    amp=(0.004+wx['wind']*0.0011)*(1+0.5*wx['rain'])
    nx=amp*(np.sin(PWx*1.7+t*2.3)*0.6+np.sin(PWx*0.9-PWz*1.3+t*1.7)*0.5+np.sin(PWz*3.1+t*3.1)*0.3)
    nz=amp*(np.sin(PWz*2.2-t*2.0)*0.7+np.sin(PWx*1.1+PWz*0.7+t*1.3)*0.5)
    if wx['rain']>0 or wx.get('storm',0):
        r3=np.random.RandomState(int(t*8))
        for k in range(int(40*wx['rain'])):
            cx_,cz_=r3.uniform(-14,14),r3.uniform(12,40); age=r3.rand()
            d=np.hypot(PWx-cx_,PWz-cz_); ring=np.exp(-((d-age*2.0)/0.35)**2)*(1-age)
            nz=nz+ring*0.03; nx=nx+ring*0.01*np.sign(PWx-cx_)
    pxr=W/HFOV; pyr=H/VFOV
    du=2*nx*pxr*0.5; dv=2*nz*pyr*0.5
    refl=bilinear(img,mir[...,0]+du,mir[...,1]+dv)
    isSky=mir[...,2]>0.5
    if isSky.any():
        rd=rdir[isSky].copy(); rd[:,0]+=2*nx[isSky]; rd[:,1]+=0; rd[:,2]+=2*nz[isSky]*0.3; rd[:,1]-=2*nz[isSky]
        rd/=np.linalg.norm(rd,axis=-1,keepdims=True)
        refl[isSky]=sky(rd,ctx)
    cosi=np.clip(-D[...,1],0,1)
    Fr=0.02+0.98*(1-cosi)**5
    Fr=np.clip(Fr*1.0+0.05,0,1)
    deep=np.array([0.008,0.022,0.026])*amb/ max(amb.mean(),1e-6)*amb.mean()*2.0
    wcol=refl*Fr[...,None]+deep*(1-Fr[...,None])
    dist=np.linalg.norm(PW-CAM,axis=-1)*UNIT; att=np.exp(-(bR*1.8+bM*0.5)[None,None]*dist[...,None]*(1+8*wx['fog']))
    wcol=wcol*att+hz*(1-att)
    if wx.get('mist',0)>0:
        m=0.7*wx['mist']*ss(20,60,np.linalg.norm(PW-CAM,axis=-1))*(0.6+0.4*fbm(PWx*0.08+t*0.15,PWz*0.08,3,30))
        wcol=wcol*(1-m[...,None]*0.8)+hz*1.25*(m[...,None]*0.8)
    img=np.where(wm[...,None],img*(1-wcov[...,None])+wcol*wcov[...,None],img)
    # ---- weather particles ----
    if wx['rain']>0:
        r4=np.random.RandomState(1)
        rc=amb*1.5+np.array([0.01,0.01,0.012])
        if flash>0: rc=rc+flash*0.5
        slant=wx['wind']*0.03
        for k in range(int(90*wx['rain'])):
            z=r4.uniform(0.2,1.0); x0=r4.uniform(-10,W+10); sp=(70+90*z)
            y=(r4.uniform(0,H+20)+t*sp)%(H+20)-10; L=1.5+4.5*z
            for q in np.linspace(0,1,int(L*2)+1):
                yy_=y-q*L; splat(img,x0+slant*yy_,yy_,rc,0.13*z*(1-q*0.6))
    if wx['snow']>0:
        r5=np.random.RandomState(2)
        for k in range(int(130*wx['snow'])):
            z=r5.uniform(0.2,1.0); sp=4+10*z
            y=(r5.uniform(0,H+4)+t*sp)%(H+4)-2
            x=(r5.uniform(0,W)+math.sin(t*1.3+k)*2*z+t*wx['wind']*0.3*z)%W
            c=amb*2.6+0.02
            splat(img,x,y,c,0.35+0.55*z)
            if z>0.75: splat(img,x+0.5,y+0.5,c,0.4)
    if flash>0.6:
        r6=np.random.RandomState(int(t))
        x=r6.uniform(30,100); y=0
        while y<20:
            nx_=x+r6.uniform(-2.2,2.2); ny_=y+r6.uniform(1,2.5)
            for q in np.linspace(0,1,6): splat(img,x+(nx_-x)*q,y+(ny_-y)*q,np.array([2.,2.,2.6]),0.9)
            x,y=nx_,ny_
    if birds:
        for k in range(5):
            bx=((t*6+k*4.3)%160)-15; by=14+k*1.3+math.sin(t+k)*0.5+(k%2)*1.5
            flap=(int(t*6+k)%2)
            c=np.array([0.004,0.004,0.006])
            splat(img,bx,by,c,0.9); splat(img,bx-1,by-flap*0.8,c,0.7); splat(img,bx+1,by-flap*0.8,c,0.7)
    if (hh>19 or hh<5) and wx['cloud']<0.5:
        px=((t*1.6)%170)-20; py=8+px*0.03
        if int(t*2)%2==0: splat(img,px,py,np.array([0.05,0.004,0.004]),1.0)
        if int(t*2+0.5)%3==0: splat(img,px+0.6,py,np.array([0.03,0.03,0.03]),0.9)
    return img,ctx
def project_pt(Pt):
    v=Pt-CAM; p=math.radians(-1.5); cp,sp=math.cos(p),math.sin(p)
    y=v[1]*cp-v[2]*sp; z=v[1]*sp+v[2]*cp
    u=v[0]/z/math.tan(HFOV/2); vv=y/z/math.tan(VFOV/2)
    return (u+1)/2*W-0.5,(1-vv)/2*H-0.5
def lum(c): return c[...,0]*0.2126+c[...,1]*0.7152+c[...,2]*0.0722
def auto_expo(img,night=0.0):
    L=np.exp(np.mean(np.log(lum(img)+1e-6)))
    return float(np.clip((0.20*(1-night)+0.05*night)/L,0.05,60))
def ref_expo(ctx,night):
    a=atmosphere(D[:24:3,::4],ctx['sun'])+np.array([0.0006,0.0009,0.0016])+twilight(D[:24:3,::4],ctx['sun'])
    if ctx['moon'][1]>0: a=a+atmosphere(D[:24:3,::4],ctx['moon'],I=22*ctx['moonI'])*0.9
    L=float(np.mean(lum(a)))
    return float(np.clip((0.30*(1-night)+0.16*night)/L,0.05,70))
def tonemap(img,expo,night=0.0):
    x=img*expo
    # moonlight grading: cooler + slightly desaturated at night
    if night>0:
        l=lum(x)[...,None]; x=x*(1-0.35*night)+l*np.array([0.75,0.9,1.25])*0.35*night
    x=np.clip(x,0,None); y=(x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14)
    y=np.clip(y,0,1)**(1/2.2)
    l=(y[...,0]*0.3+y[...,1]*0.59+y[...,2]*0.11)[...,None]
    y=l+(y-l)*1.25                                    # a touch more colour
    y=np.clip(y,0,1); y=y+0.12*(y*y*(3-2*y)-y)*1.0       # gentle S-curve
    return np.clip(y,0,1)
def to_pil(a): return Image.fromarray((np.clip(a,0,1)*255+.5).astype(np.uint8))
def ui(im,temp,label=None,sub=None):
    d=ImageDraw.Draw(im)
    f=F('InterDisplay-SemiBold.otf',19)
    for dx,dy in ((0,1),(1,1),(1,0)): d.text((4+dx,2+dy),f"{temp}°",font=f,fill=(0,0,0))
    d.text((4,2),f"{temp}°",font=f,fill=(255,255,255))
    if label:
        d.fontmode='1'; fl=F('Inter-SemiBold.otf',10)
        d.text((124,4),label,font=fl,fill=(0,0,0),anchor='ra'); d.text((123,3),label,font=fl,fill=(255,255,255),anchor='ra')
    if sub:
        d.fontmode='1'; fl=F('Inter-SemiBold.otf',10)
        d.text((6,25),sub,font=fl,fill=(0,0,0)); d.text((5,24),sub,font=fl,fill=(235,240,250))
    return im
def led(im,p=5):
    a=np.asarray(im).astype(float)/255
    big=np.kron(a,np.ones((p,p,1)))
    yy,xx=np.mgrid[0:p,0:p]; m=np.clip((p*0.47-np.sqrt((xx-p/2+.5)**2+(yy-p/2+.5)**2))+0.5,0,1)
    mask=np.tile(m,(im.height,im.width))[...,None]
    return to_pil(big*mask+np.array([.04,.04,.05])*(1-mask))
