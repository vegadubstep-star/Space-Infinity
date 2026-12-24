"""Full16 detuned technical sinusoidal PM reconstruction reference.
Model only, no DAW or musical composition. Each tap has independent carrier
phase and frequency, shared sine modulator, moving amount. Periodic integer
frequencies to avoid circular-boundary artifacts.
"""
import csv, pathlib, numpy as np
from fm_event_model import sample_events,apply_events,db
root=pathlib.Path(__file__).parent
coeff=np.loadtxt(root/'smooth_fir_coefficients.csv',delimiter=',',skiprows=1)[:,2]
def fir(s):
 out=coeff[0]*s
 for k in range(1,25):out+=coeff[k]*(np.roll(s,k)+np.roll(s,-k))
 return out
rows=[]
for host,hz,motion in [(48000,443,17),(48000,443,701),(48000,881,17),(48000,881,701),(96000,881,701)]:
    taps=16;freq=hz+np.rint(np.linspace(-.014,.014,taps)*hz).astype(int)
    offsets=(.117+np.arange(taps)*.071)%1
    stereo=np.linspace(-1,1,taps)*.9
    # Fourier reference for smooth modulation component: use directly shared
    # discrete FIR, no stationary frequency response oracle. Phase wandering
    # is an explicit additional known sinusoidal phase component at 3Hz.
    modulation_hz=hz*2
    def mod(t):
        amp=.6+.3*np.sin(2*np.pi*motion*t+.231)
        ampd=.3*2*np.pi*motion*np.cos(2*np.pi*motion*t+.231)
        theta=2*np.pi*modulation_hz*t+.137
        return amp*np.sin(theta),ampd*np.sin(theta)+amp*2*np.pi*modulation_hz*np.cos(theta)
    t=np.arange(host)/host;shared=mod(t)[0];sharedcor=2*(fir(shared)-shared)
    results={}
    for factor in (1,2,4,8,16,32):
        tt=np.arange(host*factor+1,dtype=float)/(host*factor);m,d=mod(tt)
        x=np.zeros((host,2));counts=[];maxper=0;netzero=0
        for i in range(taps):
            drift=.0007*np.sin(2*np.pi*3*tt+.31*i)
            dd=.0007*2*np.pi*3*np.cos(2*np.pi*3*tt+.31*i)
            q=tt*freq[i]+offsets[i]+m+drift
            v=(freq[i]+d+dd)/(host*factor)
            et,sign,_,nz,mx=sample_events(q,v)
            raw=2*(q[:-1:factor]%1)-1
            sm=drift[:-1:factor]
            y=apply_events(raw,et/factor,sign)+sharedcor+2*(fir(sm)-sm)
            # Fixed 1/N mid and linear stereo weights; not actual synth gains.
            x[:,0]+=y*(1+stereo[i])/taps;x[:,1]+=y*(1-stereo[i])/taps
            counts.append(len(et));maxper=max(maxper,mx);netzero+=nz
        results[factor]=(x,counts,maxper,netzero)
        print(host,hz,motion,factor,sum(counts),maxper,netzero,flush=True)
    ref,refcounts,_,_=results[32]
    for factor,(x,count,maxper,nz) in results.items():
        err=x-ref;relative=db(np.mean(err*err)/np.mean(ref*ref))
        mono=x.mean(axis=1);peak=np.max(abs(x));rms=np.sqrt(np.mean(x*x))
        rows.append(dict(host=host,hz=hz,mod_hz=modulation_hz,amount_motion_hz=motion,factor=factor,taps=taps,
                         actual_min_hz=int(freq.min()),actual_max_hz=int(freq.max()),events=sum(count),reference_events=sum(refcounts),
                         taps_event_count_exact=sum(a==b for a,b in zip(count,refcounts)),event_count_abs_difference=sum(abs(a-b) for a,b in zip(count,refcounts)),
                         nonmonotone_net_zero_intervals=nz,max_sub_events=maxper,reference_relative_error_db=relative,rms_dbfs=20*np.log10(rms),
                         crest_db=20*np.log10(peak/rms),mono_dbfs=db(np.mean(mono**2)),correlation=float(np.corrcoef(x.T)[0,1]),max_step=float(np.max(abs(np.diff(x,axis=0))))))
    with (root/'moving_detune.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
