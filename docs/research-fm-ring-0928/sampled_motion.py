"""Unknown-intermediate-motion model: observed host PM sample values only.
Look-ahead finite differences are possible with the pre-existing fixed
latency but do not ensure true crossing counts. Technical numeric results.
"""
import csv,pathlib,numpy as np
from fm_event_model import sample_events,apply_events,db
root=pathlib.Path(__file__).parent
coeff=np.loadtxt(root/'smooth_fir_coefficients.csv',delimiter=',',skiprows=1)[:,2]
def fir(s):
 out=coeff[0]*s
 for k in range(1,25):out+=coeff[k]*(np.roll(s,k)+np.roll(s,-k))
 return out
rows=[]
for host,hz,motion in [(48000,443,701),(48000,881,17),(48000,881,701),(96000,881,701)]:
    taps=16;freq=hz+np.rint(np.linspace(-.014,.014,taps)*hz).astype(int)
    offsets=(.117+np.arange(taps)*.071)%1;stereo=np.linspace(-1,1,taps)*.9
    def smooth(t,i):
        amp=.6+.3*np.sin(2*np.pi*motion*t+.231);ampd=.3*2*np.pi*motion*np.cos(2*np.pi*motion*t+.231)
        theta=2*np.pi*hz*2*t+.137;dr=.0007*np.sin(2*np.pi*3*t+.31*i)
        return amp*np.sin(theta)+dr, ampd*np.sin(theta)+amp*2*np.pi*hz*2*np.cos(theta)+.0007*2*np.pi*3*np.cos(2*np.pi*3*t+.31*i)
    results={}
    for name in ('ref32','exact_host_derivative','linear','2point','4point','6point'):
        factor=32 if name=='ref32' else 1
        tt=np.arange(host*factor+1)/(host*factor);x=np.zeros((host,2));counts=[];netzero=0
        for i in range(taps):
            sm,sd=smooth(tt,i);q=tt*freq[i]+offsets[i]+sm
            if name in ('ref32','exact_host_derivative'):d=(freq[i]+sd)/(host*factor)
            elif name=='linear':d=None
            else:
                # Quantized observed host modulator term, exact carrier
                # phase; higher-order stencil over neighboring observed
                # sample positions, requiring 1-3 future samples.
                te=np.arange(-3,host+4)/host;se=smooth(te,i)[0].astype(np.float32).astype(float)
                qe=te*freq[i]+offsets[i]+se
                q=qe[3:-3]
                if name=='2point':d=(qe[4:-2]-qe[2:-4])/2
                elif name=='4point':d=(-qe[5:-1]+8*qe[4:-2]-8*qe[2:-4]+qe[1:-5])/12
                else:d=(qe[6:]-9*qe[5:-1]+45*qe[4:-2]-45*qe[2:-4]+9*qe[1:-5]-qe[:-6])/60
                assert len(q)==len(d)==host+1
            et,sign,_,nz,_=sample_events(q,d)
            raw=2*(q[:-1:factor]%1)-1;s=sm[:-1:factor]
            y=apply_events(raw,et/factor,sign)+2*(fir(s)-s)
            x[:,0]+=y*(1+stereo[i])/taps;x[:,1]+=y*(1-stereo[i])/taps
            counts.append(len(et));netzero+=nz
        results[name]=(x,counts,netzero)
        print(host,hz,motion,name,sum(counts),netzero,flush=True)
    ref,refcounts,_=results['ref32']
    for name,(x,c,nz) in results.items():
        rows.append(dict(host=host,hz=hz,motion_hz=motion,method=name,taps=taps,events=sum(c),reference_events=sum(refcounts),taps_event_count_exact=sum(a==b for a,b in zip(c,refcounts)),event_count_abs_difference=sum(abs(a-b) for a,b in zip(c,refcounts)),netzero_intervals=nz,reference_relative_error_db=db(np.mean((x-ref)**2)/np.mean(ref*ref)),mono_dbfs=db(np.mean(x.mean(axis=1)**2)),correlation=np.corrcoef(x.T)[0,1],max_step=np.max(abs(np.diff(x,axis=0)))))
    with (root/'sampled_motion.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
