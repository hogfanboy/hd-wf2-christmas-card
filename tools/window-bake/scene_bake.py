# Living window, step 1 of 2: ray-march the lake scene offline into per-pixel layers (scene.npz).
# Usage: python3 scene_bake.py <outDir>. Then window_pack.py turns scene.npz into the card's window.pjw.
# per-pixel sun-shadow over the day, water mirror lookup). All at 128x64.
import numpy as np, math, time, os, sys
OUT=sys.argv[1] if len(sys.argv)>1 else '/tmp/wx2'

W,H,SS=128,64,4; SW,SH=W*SS,H*SS
CAM=np.array([0.,3.2,0.]); PITCH=math.radians(-1.5); HFOV=math.radians(64)
rng=np.random.RandomState(7)
PERM=rng.permutation(4096)
def hash2(ix,iz,seed=0):
    return (PERM[(PERM[(ix+seed*131)&4095]+iz)&4095])/4095.0
def vnoise(x,z,seed=0):
    ix=np.floor(x).astype(np.int64); iz=np.floor(z).astype(np.int64); fx=x-ix; fz=z-iz
    ux=fx*fx*(3-2*fx); uz=fz*fz*(3-2*fz)
    a=hash2(ix,iz,seed); b=hash2(ix+1,iz,seed); c=hash2(ix,iz+1,seed); d=hash2(ix+1,iz+1,seed)
    return a+(b-a)*ux+(c-a)*uz+(a-b-c+d)*ux*uz
def fbm(x,z,o=5,seed=0):
    s=0; amp=0.5; f=1
    for i in range(o):
        s=s+amp*vnoise(x*f,z*f,seed+i); amp*=0.5; f*=2.03
    return s/(1-0.5**o)
def ridged(x,z,o=6,seed=0):
    s=0; amp=0.5; f=1; w=1
    for i in range(o):
        n=1-np.abs(vnoise(x*f,z*f,seed+i)*2-1); n=n*n*w; w=np.clip(n*1.6,0,1)
        s=s+amp*n; amp*=0.5; f*=2.1
    return s
def ss(a,b,x):
    t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
CAB=dict(cx=6.4,cz=17.6,hw=0.95,hd=1.1,wall=0.85,roof=0.85)
def ground(x,z):
    shore=11.0+1.5*(fbm(x*0.06,3.3,3,1)-0.5)*2+13.5*ss(0.5,9.5,x)+5*ss(-5,-16,x)
    bank=np.minimum(np.maximum(shore-z,0)*0.38,4.2)
    zf=74+8*(fbm(x*0.025,9.1,3,2)-0.5)*2
    far=ss(zf-3,zf+9,z)*(3.5+6*fbm(x*0.035,z*0.035,4,3))
    mount=ss(140,220,z)*(6+40*ridged(x*0.011+3.7,z*0.011,6,4))
    side=11*np.exp(-((x+34)/13)**2)*ss(8,26,z)*ss(105,60,z)*(0.7+0.6*fbm(x*0.05,z*0.05,3,5))
    sideR=7*np.exp(-((x-40)/12)**2)*ss(10,30,z)*ss(100,55,z)
    h=-2+bank+far+mount+side+sideR+0.35*(fbm(x*0.25,z*0.25,3,6)-0.5)
    # flatten cabin site
    c=CAB; site=np.exp(-(((x-c['cx'])/2.2)**2+((z-c['cz'])/1.8)**2)**2)
    g0=ground_site()
    return h*(1-site)+g0*site
_G0=None
def ground_site():
    global _G0
    if _G0 is None:
        _G0=0.0; x=np.array([CAB['cx']]); z=np.array([CAB['cz']])
        shore=11.0+1.5*(fbm(x*0.06,3.3,3,1)-0.5)*2+13.5*ss(0.5,9.5,x)+5*ss(-5,-16,x)
        _G0=float(-2+min(max(shore[0]-z[0],0)*0.38,4.2))+0.05
        _G0=max(_G0,0.6)
    return _G0
def tree_dens(x,z,g):
    c=CAB
    d=ss(0.25,0.9,g)
    near=(z<22)*np.maximum(ss(-5,-8,x),ss(9.5,11.5,x)*ss(14,17,z))     # keep the centre of the view open
    farb=(z>=22)
    d=d*np.where(farb,0.85,0.95*near)
    d=d*(1-ss(16,24,g))                          # tree line on the mountain
    d=d*(np.hypot((x-c['cx'])/1.9,(z-c['cz'])/1.5)>1)  # clearing round the cabin
    return d
CELL=1.25
def trees(x,z):
    """returns tree top height (or -inf) and relative height in tree (0 base..1 tip)"""
    best=np.full(x.shape,-1e9); rel=np.zeros(x.shape)
    cx0=np.floor(x/CELL).astype(np.int64); cz0=np.floor(z/CELL).astype(np.int64)
    for dx in (-1,0,1):
        for dz in (-1,0,1):
            ix=cx0+dx; iz=cz0+dz
            jx=hash2(ix,iz,40); jz=hash2(ix,iz,41); p=hash2(ix,iz,42); s=hash2(ix,iz,43)
            tx=(ix+0.15+0.7*jx)*CELL; tz=(iz+0.15+0.7*jz)*CELL
            g=ground(tx,tz)
            ok=p<tree_dens(tx,tz,g)
            ht=1.9+1.8*s; r=0.38*ht
            d=np.hypot(x-tx,z-tz)
            prof=1-d/r
            jag=0.10*np.abs(np.sin(prof*ht*4.5))   # tiers of branches
            top=np.where(ok&(prof>0),g+ht*np.clip(prof-jag*0.5,0,1),-1e9)
            better=top>best
            rel=np.where(better,np.clip(prof,0,1),rel); best=np.maximum(best,top)
    return best,rel
def cabin_h(x,z):
    c=CAB; g0=ground_site()
    lx=np.abs(x-c['cx']); lz=np.abs(z-c['cz'])
    inroof=(lx<c['hw']+0.18)&(lz<c['hd']+0.12)
    roof=g0+c['wall']+c['roof']*(1-lx/(c['hw']+0.18))      # ridge runs away from us: gable faces the lake
    walls=(lx<c['hw'])&(lz<c['hd'])
    h=np.where(inroof,roof,-1e9)
    h=np.where(walls,np.maximum(h,g0+c['wall']),h)
    chim=(np.abs(x-(c['cx']+0.45))<0.11)&(np.abs(z-(c['cz']+0.5))<0.11)
    h=np.where(chim,g0+c['wall']+c['roof']*0.6+0.5,h)
    return h
# ---- precompute height grids ----
GRIDS=[]
def make_grid(x0,x1,z0,z1,res):
    xs=np.arange(x0,x1+res,res); zs=np.arange(z0,z1+res,res)
    X,Z=np.meshgrid(xs,zs)
    g=ground(X,Z); tt,rel=trees(X,Z) if z1<=150 else (np.full(X.shape,-1e9),np.zeros(X.shape))
    cb=cabin_h(X,Z) if res<0.2 else np.full(X.shape,-1e9)
    h=np.maximum(np.maximum(g,tt),cb)
    return dict(x0=x0,z0=z0,res=res,nx=len(xs),nz=len(zs),h=h,g=g,tree=(tt>g+0.02)&(tt>=cb),rel=rel,cab=cb>=np.maximum(g,tt))
def sample(G,x,z,key='h'):
    fx=(x-G['x0'])/G['res']; fz=(z-G['z0'])/G['res']
    ix=np.clip(np.floor(fx).astype(np.int64),0,G['nx']-2); iz=np.clip(np.floor(fz).astype(np.int64),0,G['nz']-2)
    tx=np.clip(fx-ix,0,1); tz=np.clip(fz-iz,0,1); A=G[key]
    if A.dtype==bool:
        return A[np.clip(np.round(fz).astype(np.int64),0,G['nz']-1),np.clip(np.round(fx).astype(np.int64),0,G['nx']-1)]
    a=A[iz,ix]; b=A[iz,ix+1]; c=A[iz+1,ix]; d=A[iz+1,ix+1]
    return (a*(1-tx)+b*tx)*(1-tz)+(c*(1-tx)+d*tx)*tz
def which(x,z):
    sel=np.full(x.shape,2)
    G=GRIDS[1]; m=(x>G['x0'])&(x<G['x0']+(G['nx']-1)*G['res'])&(z>G['z0'])&(z<G['z0']+(G['nz']-1)*G['res']); sel[m]=1
    G=GRIDS[0]; m=(x>G['x0'])&(x<G['x0']+(G['nx']-1)*G['res'])&(z>G['z0'])&(z<G['z0']+(G['nz']-1)*G['res']); sel[m]=0
    return sel
def Hf(x,z,key='h'):
    sel=which(x,z); out=np.zeros(x.shape) if key in('h','g','rel') else np.zeros(x.shape,bool)
    for k in range(3):
        m=sel==k
        if m.any(): out[m]=sample(GRIDS[k],x[m],z[m],key)
    return out
def march(o,d,tmax=520,tmin=0.05,k=0.006,dtmin=0.012):
    n=len(d); t=np.full(n,tmin); hit=np.zeros(n,bool); act=np.ones(n,bool)
    while act.any():
        idx=np.nonzero(act)[0]
        p=o[idx]+d[idx]*t[idx,None]
        h=Hf(p[:,0],p[:,2])
        below=p[:,1]<h
        hit[idx[below]]=True; act[idx[below]]=False
        dt=np.maximum(dtmin,k*t[idx])
        t[idx[~below]]+=dt[~below]
        gone=(t[idx]>tmax)|((p[:,1]>62)&(d[idx,1]>0))
        act[idx[gone&~below]]=False
    # bisection refine
    hi=t.copy(); lo=np.maximum(t-np.maximum(dtmin,k*t),0)
    for i in range(10):
        mid=(lo+hi)/2; p=o+d*mid[:,None]; b=p[:,1]<Hf(p[:,0],p[:,2])
        hi=np.where(b&hit,mid,hi); lo=np.where(~b&hit,mid,lo)
    return np.where(hit,hi,np.inf),hit
def cam_dirs(w,h,jit=True):
    j=np.arange(w); i=np.arange(h)
    u=((j+0.5)/w*2-1)*math.tan(HFOV/2); v=(1-(i+0.5)/h*2)*math.tan(HFOV/2)*h/w
    U,V=np.meshgrid(u,v)
    d=np.stack([U,V,np.ones_like(U)],-1)
    cp,sp=math.cos(PITCH),math.sin(PITCH)
    d=np.stack([d[...,0],d[...,1]*cp+d[...,2]*sp,-d[...,1]*sp+d[...,2]*cp],-1)
    return d/np.linalg.norm(d,axis=-1,keepdims=True)
def project(P):
    v=P-CAM; cp,sp=math.cos(PITCH),math.sin(PITCH)
    y=v[...,1]*cp-v[...,2]*sp; z=v[...,1]*sp+v[...,2]*cp; x=v[...,0]
    u=x/z/math.tan(HFOV/2); vv=y/z/(math.tan(HFOV/2)*H_/W_)
    return (u+1)/2*W_-0.5,(1-vv)/2*H_-0.5,z
W_,H_=W,H
def normal_at(P,t):
    e=np.maximum(0.03,0.0025*t)
    x,z=P[:,0],P[:,2]
    hx=(Hf(x+e,z)-Hf(x-e,z))/(2*e); hz=(Hf(x,z+e)-Hf(x,z-e))/(2*e)
    n=np.stack([-hx,np.ones_like(hx),-hz],-1); return n/np.linalg.norm(n,axis=-1,keepdims=True)
if __name__=='__main__':
    t0=time.time()
    GRIDS.append(make_grid(-26,26,0.5,30,0.06))
    GRIDS.append(make_grid(-140,140,0,150,0.3))
    GRIDS.append(make_grid(-420,420,0,520,1.5))
    print('grids',time.time()-t0)
    D=cam_dirs(SW,SH).reshape(-1,3); O=np.repeat(CAM[None],len(D),0)
    T,hit=march(O,D); print('march',time.time()-t0)
    tw=np.where(D[:,1]<0,(0-CAM[1])/np.minimum(D[:,1],-1e-6),np.inf)
    water=tw<T
    surf=hit&~water; sky=~hit&~water
    P=O+D*np.where(surf,T,0)[:,None]
    N=np.zeros_like(P); N[surf]=normal_at(P[surf],T[surf])
    alb=np.zeros_like(P); emis=np.zeros(len(D)); foli=np.zeros(len(D)); snowable=np.zeros(len(D))
    x,y,z=P[:,0],P[:,1],P[:,2]
    istree=np.zeros(len(D),bool); istree[surf]=Hf(x[surf],z[surf],'tree')
    iscab=surf&(np.abs(x-CAB['cx'])<CAB['hw']+0.2)&(np.abs(z-CAB['cz'])<CAB['hd']+0.15)&(y>ground_site()+0.02)
    rel=np.zeros(len(D)); rel[surf]=Hf(x[surf],z[surf],'rel')
    g=np.zeros(len(D)); g[surf]=Hf(x[surf],z[surf],'g')
    slope=N[:,1]
    n1=fbm(x*0.4,z*0.4,3,9)
    grass=np.array([0.10,0.16,0.06]); rock=np.array([0.20,0.18,0.16]); dirt=np.array([0.24,0.2,0.14]); snowc=np.array([0.82,0.85,0.9])
    a=np.where((slope>0.66)[:,None],grass,rock)
    a=np.where(((y<0.18)&(y>-0.4))[:,None],dirt,a)
    a=np.where(((y>22+5*n1)&(slope>0.5))[:,None],snowc,a)
    a=a*(0.8+0.4*n1)[:,None]
    tc=np.array([0.035,0.075,0.045])*(0.75+0.5*n1)[:,None]
    a=np.where(istree[:,None],tc,a)
    foli=np.where(istree,np.clip(1-rel,0,1),0)
    # cabin
    c=CAB; g0=ground_site()
    dzf=np.abs(z-(c['cz']-c['hd']-0.12)); dxl=np.abs(x-(c['cx']-c['hw']-0.18))
    lxp=np.abs(x-c['cx'])
    gable=g0+c['wall']+c['roof']*(1-lxp/(c['hw']+0.18))
    front=iscab&(dzf<0.08)&(lxp<c['hw']+0.18)&(y<gable-0.04)
    left=iscab&~front&(dxl<0.08)&(y<g0+c['wall']-0.01)
    wall=front|left
    wood=np.array([0.30,0.05,0.04]); roofc=np.array([0.07,0.07,0.08])
    a=np.where((iscab&~wall)[:,None],roofc,a); a=np.where(wall[:,None],wood,a)
    N[front]=[0,0,-1]; N[left]=[-1,0,0]
    wy=(y>g0+0.30)&(y<g0+0.66)
    win1=front&wy&(np.abs(np.abs(x-c['cx'])-0.48)<0.17)
    win2=left&wy&(np.abs(np.abs(z-c['cz'])-0.45)<0.18)
    trim=front&(y>g0+c['wall']+0.15)&(y<g0+c['wall']+0.38)&(lxp<0.12)   # little attic window
    a=np.where((win1|win2|trim)[:,None],np.array([0.04,0.05,0.07]),a)
    emis=np.where(win1|trim,1,np.where(win2,2,0))
    print('cab',iscab.sum(),'front',front.sum(),'left',left.sum(),'win',win1.sum(),win2.sum(),trim.sum(),'g0',g0)
    sel=iscab; print('y range',y[sel].min() if sel.any() else 0,y[sel].max() if sel.any() else 0,'z',z[sel].min() if sel.any() else 0)
    snowable=np.where(surf,ss(0.55,0.85,N[:,1])*(~wall),0)
    # ---- downsample to 128x64 ----
    def lo(arr,mask):
        m=mask.reshape(H,SS,W,SS).astype(float)
        if arr.ndim==1: arr=arr[:,None]
        A=arr.reshape(H,SS,W,SS,-1)*m[...,None]
        s=m.sum((1,3)); return (A.sum((1,3))/np.maximum(s,1e-9)[...,None]), s/(SS*SS)
    albL,cov=lo(alb if False else a,surf)
    NL,_=lo(N,surf); NL/=np.maximum(np.linalg.norm(NL,axis=-1,keepdims=True),1e-6)
    PL,_=lo(P,surf); TL,_=lo(np.where(surf,T,0),surf)
    folL,_=lo(foli,surf); snL,_=lo(snowable,surf)
    e1,_=lo((emis==1).astype(float),np.ones(len(D),bool)); e2,_=lo((emis==2).astype(float),np.ones(len(D),bool))
    _,wcov=lo(np.zeros(len(D)),water); _,scov=lo(np.zeros(len(D)),sky)
    # water points + mirror lookup
    PW=O+D*np.where(water,tw,0)[:,None]; PWL,_=lo(PW,water)
    DL=cam_dirs(W,H)
    print('downsample',time.time()-t0)
    # reflected ray from each low-res water pixel
    wm=wcov[...,0]>0.01 if wcov.ndim==3 else wcov>0.01
    wcov=wcov.reshape(H,W); scov=scov.reshape(H,W); cov=cov.reshape(H,W)
    wm=wcov>0.01
    Pw=PWL.reshape(H,W,3)[wm]; dv=DL[wm]; r=dv*np.array([1,-1,1])
    tr,hr=march(Pw+r*0.01,r,tmin=0.2)
    Ph=Pw+r*np.where(hr,tr,0)[:,None]
    u,v,_=project(Ph)
    mir=np.full((H,W,3),-1.0)   # (u,v,isSky) ; for sky store the reflected direction instead
    mu=np.where(hr,u,-1); mv=np.where(hr,v,-1)
    mir[wm,0]=mu; mir[wm,1]=mv; mir[wm,2]=(~hr).astype(float)
    rdir=np.zeros((H,W,3)); rdir[wm]=r
    print('mirror',time.time()-t0)
    # sun-shadow over the day: 48 sun positions along the December path (param s 0..1 sunrise->sunset, extended)
    S=np.linspace(-0.08,1.08,48)
    PATHS={'winter':(120,240,27)}
    sm=cov>0.02
    Ps=PL.reshape(H,W,3)[sm]; Ns=NL.reshape(H,W,3)[sm]
    LITS={}
    for name,(a0,a1,el) in PATHS.items():
        lit=np.zeros((48,sm.sum()))
        for i,s in enumerate(S):
            A=math.radians(a0+(a1-a0)*s); e=math.radians(el*math.sin(math.pi*s))
            L=np.array([math.cos(A)*math.cos(e),math.sin(e),-math.sin(A)*math.cos(e)])
            if L[1]<-0.02: continue
            Ld=np.repeat(L[None],len(Ps),0)
            tt,hh=march(Ps+Ns*0.06+Ld*0.05,Ld,tmax=400,tmin=0.05,k=0.02,dtmin=0.04)
            lit[i]=~hh
        LITS[name]=lit
    lit=LITS['winter']
    print('shadows',time.time()-t0)
    np.savez_compressed(os.path.join(OUT,'scene.npz'),alb=albL.reshape(H,W,3),N=NL.reshape(H,W,3),P=PL.reshape(H,W,3),T=TL.reshape(H,W),
        cov=cov,wcov=wcov,scov=scov,fol=folL.reshape(H,W),snow=snL.reshape(H,W),e1=e1.reshape(H,W),e2=e2.reshape(H,W),
        PW=PWL.reshape(H,W,3),mir=mir,rdir=rdir,D=DL,S=S,lit=lit,sm=sm,g0=ground_site())
    print('done',time.time()-t0)
