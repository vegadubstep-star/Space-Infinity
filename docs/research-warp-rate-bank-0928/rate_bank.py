"""Nonmusical DSP model: dense log-rate lattice of *actual smooth response*, not harmonic-cutoff mips."""
import numpy as np, pandas as pd
from scipy.special import sici
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[3]/'work-twentyfirst/local/warp-grid'))
import event_factor as ef
from test import raw
from scipy.fft import rfft,irfft
R=24;fc=.42
def H(f):
    # Continuous analytic four-term BH-windowed sinc; optional clean
    # normalized triangle convolution corresponding to a .25-host-sample half-width.
    return ef.H(f)*np.sinc(np.asarray(f)*.25)**2
def plan(density,max_phase=4096):
    # log-step grid, cover low pitch down to 9.375 Hz at 96k
    # and high pitch below Nyquist. Pad two grid points at ends for cubic.
    loglo=-14.;loghi=-1.
    rate=2**np.arange(loglo-1/density,loghi+2/density,1/density)
    # anti-image phase samples: at least 8 per highest significant harmonic, min64
    sizes=np.minimum(max_phase,np.maximum(64,2**np.ceil(np.log2(8*.60/rate)))).astype(int)
    return rate,sizes
def bank(density,max_phase=4096):
    steps,sizes=plan(density,max_phase)
    banks=[]
    for step,N in zip(steps,sizes):
        k=np.arange(1,N//2);w=2j*np.pi*k
        response=H(k*step)
        y=np.zeros(N//2+1,complex)
        y[1:-1]=-2/w*response*N
        saw=irfft(y,n=N).astype(np.float32)
        y[1:-1]=1/(w*w)*response*N
        q=irfft(y,n=N).astype(np.float32)
        banks.append((saw,q))
    return banks,steps,sizes
def interp(t,p,order):
    N=len(t);x=np.mod(p,1)*N;i=x.astype(np.int64);u=x-i
    if order==1:return (1-u)*t[i]+u*t[(i+1)%N]
    if order==3:
        a=t[(i-1)%N];b=t[i];c=t[(i+1)%N];d=t[(i+2)%N]
        return -.5*u*(u-1)*(u-2)/3*a+.5*(u+1)*(u-1)*(u-2)*b-.5*(u+1)*u*(u-2)*c+(u+1)*u*(u-1)/6*d
    y=np.zeros_like(u)
    for j in range(-2,4):
        wt=np.ones_like(u)
        for k in range(-2,4):
            if k!=j:wt*= (u-k)/(j-k)
        y+=wt*t[(i+j)%N]
    return y
# scalar step in static; vector step supported moving relative-speed diagnostic
def lookup(B,step,p,kind,phaseorder,rateorder):
    banks,steps,_=B
    step=np.broadcast_to(step,p.shape)
    l=np.log2(np.maximum(step,steps[0]))
    q=(l-np.log2(steps[0]))/(np.log2(steps[1])-np.log2(steps[0]))
    q=np.clip(q,0,len(steps)-1.000001);i=q.astype(int);u=q-i
    out=np.zeros_like(p)
    nodes=[0,1] if rateorder==1 else [-1,0,1,2]
    for j in nodes:
        if rateorder==1:wt=(1-u) if j==0 else u
        else:
            wt=np.ones_like(u)
            for k in nodes:
                if k!=j:wt*= (u-k)/(j-k)
        for s in np.unique(i):
            mask=i==s;x=np.clip(s+j,0,len(steps)-1)
            out[mask]+=wt[mask]*interp(banks[x][kind],p[mask],phaseorder)
    return out
def shape(mode,a):
    if mode=='mirror':return .5,4*a,a/2
    s=.5+.45*a
    return s,1/s-1/(1-s),.5-s
def read(B,p,step,mode,a,po,ro,ds=0.):
    s,j,dc=shape(mode,a)
    return lookup(B,step,p,0,po,ro)+j*(lookup(B,step,p,1,po,ro)-lookup(B,np.abs(step-ds),p-s,1,po,ro))+dc
def reference(mode,rate,f,a):
    n=rate; k=np.arange(n//2+1); s,j,dc=shape(mode,a);sp=np.zeros(len(k),complex);sp[0]=dc*n
    h=np.arange(1,(len(k)-1)//f+1); w=2j*np.pi*h
    sp[h*f]=n*(-2/w+j*(1-np.exp(-w*s))/(w*w))*H(h*f/rate)
    return irfft(sp,n=n)
def energy(y,r):return 10*np.log10(max(1e-300,np.mean((y-r)**2)/np.mean(r*r)))
def main():
    rows=[]
    # 2160 rows; use 0.25s coherent frequencies multiples of4 to reduce computation.
    for density in [8,16,32]:
      for maxphase in [1024,4096]:
        B=bank(density,maxphase); print('bank',density,maxphase,len(B[0]),2*4*sum(B[2]),flush=True)
        for po,ro in [(3,1),(5,1),(3,3),(5,3)]:
          for rate in [44100,48000,96000]:
            for f in [112,440,880,1760,3520]:
              n=rate//4;t=np.arange(n)/rate;p=(f*t)%1
              for mode in ['mirror','pwm']:
                for a in [.237,.751,.937]:
                  ref=reference(mode,rate,f,a)[0:n]; y=read(B,p,f/rate,mode,a,po,ro)
                  # Parseval difference on common time grid; includes harmonic and nonharmonic error, NOT alias alone.
                  sp=rfft(y);ids=np.arange(1,(len(sp)-1)//(f//4)+1)*(f//4)
                  mask=np.ones(len(sp),bool);mask[0]=False;mask[ids]=False
                  nonharm=10*np.log10(max(1e-300,np.sum(abs(sp[mask])**2)/abs(sp[f//4])**2))
                  rows.append((density,maxphase,po,ro,rate,f,mode,a,2*4*sum(B[2]),energy(y,ref),nonharm))
    pd.DataFrame(rows,columns='density maxphase phase_order rate_order rate freq mode amount bytes error_db nonharmonic_dbc'.split()).to_csv('static.csv',index=False)
if __name__=='__main__':main()
