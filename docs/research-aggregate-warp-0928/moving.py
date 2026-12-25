"""Independent mathematical source model, no plugin audio or music.
FOH convolution and local crossing residuals, common original StepTable
time kernel. Convergence via subgrid refinements, not absolute ground truth.
"""
import numpy as np
from scipy.signal import fftconvolve
import csv, pathlib
root=pathlib.Path(__file__).parent
tab=np.loadtxt(root/"table.csv",delimiter=",")
x=np.arange(len(tab))/256
def R(t):return np.interp(np.abs(t),x,tab[:,1],right=0)
def E(t):return np.where(t>=0,1.,-1.)*np.interp(np.abs(t),x,tab[:,0],right=0)
def shape(mode,a):
    if mode==2:return np.full_like(a,.5),2*(1+a),2*(1-a)
    s=.5+.45*a;return s,1/s,1/(1-s)
def render(fs,pitch,motion,mode,factor):
    n=int(fs*.12);h=1/factor
    t=np.arange(n*factor+1,dtype=np.float64)*h
    a=.50+.35*np.sin(2*np.pi*motion/fs*t+.23)
    s,A,B=shape(mode,a)
    raw=np.zeros((2,len(t)),dtype=np.float64)
    corr=np.zeros((2,n+1));direct=np.zeros_like(corr)
    wraps=splits=backwards=0
    for v in range(16):
        spread=(v-7.5)/7.5
        # Analytic small continuous detune drift, no arbitrary user automation.
        rate=pitch/fs*2**(spread*.4/12)
        omega=2*np.pi*17/fs
        phase=rate*(t+.013/omega*(np.sin(omega*t+v*.13)-np.sin(v*.13)))+np.fmod(.073*v+.017,1.)
        p=phase%1
        y=np.where(p<s,A*p-1,A*s+B*(p-s)-1)
        weights=np.array([1/16,spread/16]);raw+=weights[:,None]*y
        def deposit(q,target_kind):
            nonlocal wraps,splits,backwards
            floors=np.floor(q).astype(np.int64)
            jumps=floors[1:]-floors[:-1]
            ids=np.flatnonzero(jumps)
            assert np.max(np.abs(jumps),initial=0)<=1
            if not len(ids):return
            sg=jumps[ids]
            target=np.where(sg>0,floors[ids+1],floors[ids])
            frac=(target-q[ids])/(q[ids+1]-q[ids])
            assert np.min(frac)>=0 and np.max(frac)<=1+1e-12
            ts=(ids+frac)*h
            at=a[ids]+frac*(a[ids+1]-a[ids]);S,AA,BB=shape(mode,at)
            dp=(phase[ids+1]-phase[ids])/h;ds=(s[ids+1]-s[ids])/h
            if target_kind=="wrap":
                assert np.all(sg==1)
                J=np.full_like(frac,-2.);D=(AA-BB)*dp;wraps+=len(ids)
            else:
                J=np.zeros_like(frac);D=sg*(BB-AA)*(dp-ds);splits+=len(ids);backwards+=int(np.sum(sg<0))
            # Exact all output sample indices within 26 samples of event.
            k=np.floor(ts).astype(np.int64)[:,None]+np.arange(-26,28)
            d=k-ts[:,None];u=k-ids[:,None]*h
            e=E(d);r=R(d);r0=R(u);r1=R(u-h)
            c=J[:,None]*(e-factor*(r0-r1))+D[:,None]*(r-(1-frac[:,None])*r0-frac[:,None]*r1)
            directc=J[:,None]*e+D[:,None]*r
            valid=(k>=0)&(k<=n)
            for ch in range(2):
                np.add.at(corr[ch],k[valid],weights[ch]*c[valid]);np.add.at(direct[ch],k[valid],weights[ch]*directc[valid])
        deposit(phase,"wrap");deposit(phase-s,"split")
    k=np.arange(-25*factor,25*factor+1)*h
    g=factor*(R(k+h)-2*R(k)+R(k-h));g[len(g)//2]+=1.
    foh=np.stack([fftconvolve(r,g,mode="same")[::factor] for r in raw])+corr
    direct=raw[:,::factor]+direct
    return foh,direct,(wraps,splits,backwards)
def db(y,ref):
    return 10*np.log10(np.sum((y-ref)**2,axis=1)/np.sum(ref**2,axis=1))
with (root/"moving.csv").open("w",newline="") as f:
    writer=csv.writer(f);writer.writerow(["rate","pitch","motion","warp","factor","method","mid_error_db","side_error_db","wraps","splits","backwards"])
    for fs,pitch,motion in [(48000,443,17),(48000,881,17),(48000,881,101),(48000,881,701),(48000,1759,701),(96000,881,701)]:
        for mode in (2,3):
            r={}
            for fac in (1,4,16,32):
                r[fac]=render(fs,pitch,motion,mode,fac)
            ref=r[32][0][:,48:-48]
            for fac,(foh,direct,events) in r.items():
                if fac==32:continue
                for method,y in [("FOH",foh),("direct",direct)]:
                    err=db(y[:,48:-48],ref)
                    writer.writerow([fs,pitch,motion,mode,fac,method,*err,*events])
            f.flush();print(fs,pitch,motion,mode,flush=True)
