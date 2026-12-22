"""Independent 4x source analysis. No native/JUCE, SAT, filter or DAW claims.

Uses Space Infinity EnsembleUnison centre positions, ratio law, original
phaseOffsets and pan distribution; all real taps, no dropped voices.
Only inspect proposed test-only alternate static weight/pan distributions.
"""
import numpy as np
from scipy.signal import resample_poly
import csv,itertools,sys
def power(x):return float(np.mean(x*x))
def db(x): return 10*np.log10(max(x,1e-30))
def shape(phase,step,wave):
    def blep(p):
        v=np.zeros_like(p)
        on=p<step; t=p[on]/step;v[on]=t+t-t*t-1
        on=p>1-step;t=(p[on]-1)/step;v[on]=t*t+t+t+1
        return v
    if wave=='saw':return 2*phase-1-blep(phase)
    if wave=='pulse':return np.where(phase<.48,1.,-1.)+blep(phase)-blep((phase-.48)%1.)
    raise ValueError(wave)
def geometry(n,osc,d,rng,rand):
    if n==1:return [(True,1.,0.,0.,0.)]
    k=1 if n%2 or n==2 else 2
    out=[]
    for tap in range(n):
        center=tap==0 if n==2 else abs(2*tap-(n-1))<=1
        if center:x=0.
        elif n==2:x=1.
        else:
            x=1-min(tap,n-1-tap)/((n-k)/2)
            if tap<n/2:x=-x
        rp=-x if n==2 and osc else x
        cents=36*d*(.28+.72*d)
        ratio=2**(cents*rp/1200.)
        phase=0. if center else (-1 if osc else 1)*np.copysign(.16+.12*abs(x),x)+.048*rand*rng.uniform(-1,1)
        pan=x*(1.17-.17*abs(x)) if n!=2 else 0. if tap==0 else -1. if osc else 1.
        altpan=pan*((-1)**((min(tap,n-1-tap)+osc)%2)) if osc else pan
        out.append((center,ratio,phase,pan,altpan))
    return out
def legacy_gain(c,co,outer,pan2,width):
    w2=c*c/co+(1-c)**2/max(1,outer)
    # Actual CircuitVoicing unisonBodyGain(weights,count).
    g=(1/np.sqrt(w2))**.65
    return g/np.sqrt(1+width*width*((1-c)/max(1,outer))**2*pan2/w2)
def expected_power(c,co,outer):
    # Coherent centre(s); decorrelated individual outer taps. No runtime
    # measurement or pumping. This is a nominal calibration, not a proof
    # of correlation on finite notes.
    return c*c+(1-c)**2/max(1,outer)
def centre_for_q(q,outer):
    r=np.sqrt(q/((1-q)*outer));return r/(1+r)
variants=[('legacy',None,False),('energy80',.80,False),('energy65',.65,False),('energy55',.55,False),('energy65_altB',.65,True)]
def measures(x,rate,base_note,note_count):
    dur=len(x)/rate
    # Attack/release not included for body measurement: isolate source.
    x=x[int(rate*.25):int(rate*min(dur,1.65))]
    m=x.mean(axis=1);s=(x[:,0]-x[:,1])*.5; pr=power(x); w=np.hanning(len(x))
    pm=abs(np.fft.rfft(m*w))**2;ps=abs(np.fft.rfft(s*w))**2;hz=np.fft.rfftfreq(len(x),1/rate)
    b=(hz>=120)&(hz<500); hi=(hz>=2000)&(hz<8000);pos=hz>=20
    f=440*2**((base_note-69)/12)
    fband=abs(hz-f)<=max(4,.025*f)
    return dict(rms=np.sqrt(pr),peak=float(np.max(abs(x))),crest=db(np.max(x*x)/pr),
        corr=float(np.corrcoef(x.T)[0,1]) if power(s)>1e-25 else 1.,
        mono_loss=db(power(m)/pr),body_mono=db(pm[b].sum()/pm[pos].sum()),
        body_stereo=db((pm[b]+ps[b]).sum()/(pm[pos]+ps[pos]).sum()),
        body_side_mid=db(ps[b].sum()/max(1e-30,pm[b].sum())),
        high_stereo=db((pm[hi]+ps[hi]).sum()/(pm[pos]+ps[pos]).sum()),
        fund_mono=db(pm[fband].sum()/pm[pos].sum()) if note_count==1 else float('nan'))
def run(rate,n,d,b,width,notes,wave,rand,case):
    sr=rate*4;T=1.8; time=np.arange(round(sr*T),dtype=np.float64)/sr
    midi=[57] if notes==1 else ([45,52,57,60,64,67,72,76] if notes==8 else [48,55,60,64])
    out=[np.zeros((len(time),2),np.float64) for _ in variants]
    rng=np.random.default_rng(441)
    co=1 if n%2 or n==2 else 2
    outer=n-co
    for note in midi:
        f=440*2**((note-69)/12)
        for osc in range(2):
            csum=np.zeros(len(time));osum=csum.copy();side=csum.copy();aside=csum.copy()
            geom=geometry(n,osc,d,rng,rand)
            pan2=sum(g[3]**2 for g in geom if not g[0])
            for center,r,phase,pan,altpan in geom:
                step=f*r/sr
                signal=shape((time*(f*r)+phase+step)%1,step,wave)
                if center:csum+=signal
                else:osum+=signal;side+=signal*pan;aside+=signal*altpan
            if n==1:legacy=1.;base=1.
            else:
                legacy=1-.46*b
                base=legacy_gain(legacy,co,outer,pan2,width)
            for k,(name,q,altB) in enumerate(variants):
                c=legacy;gain=base
                # For exact legacy state and a distinct optional mode: no
                # alternate weights for 1..7, zero blend or zero detune;
                # weight change fades in smoothly in 0.12..0.5 detune.
                if q is not None and n>=8 and b>0 and d>0:
                    t=np.clip((d-.12)/.38,0,1);t=t*t*(3-2*t)*min(1,b/.75)
                    c=legacy+t*(centre_for_q(q,outer)-legacy)
                    # Use nominal coherent-centre energy instead of treating
                    # identical centre taps as decorrelated. Bound extra
                    # static gain to +3dB to avoid new peaks at low detune.
                    gain=base*min(10**(3/20),np.sqrt(expected_power(legacy,co,outer)/expected_power(c,co,outer)))
                m=(c/co*csum+(1-c)/max(1,outer)*osum)*gain*.5
                sd=(1-c)/max(1,outer)*(aside if altB and n>=8 and d>.12 and b>0 else side)*width*gain*.5
                out[k][:,0]+=m+sd;out[k][:,1]+=m-sd
    # Same full source 4x and same linear high-quality offline downsampler
    # for all cases. This is NOT the plugin's actual oversampling filter.
    result=[]
    for (name,*_),x in zip(variants,out):
        dec=resample_poly(x,1,4,axis=0)
        m=measures(dec,rate,midi[0],notes)
        result.append(dict(case=case,rate=rate,taps=n,oscillators=2,notes=notes,shape=wave,detune=d,blend=b,width=width,random=rand,variant=name,**m))
    a=result[0]
    for r in result:
        r['level_match_gain_db']=20*np.log10(a['rms']/r['rms'])
        r['matched_peak_delta_db']=20*np.log10(r['peak']/a['peak'])+r['level_match_gain_db']
        for key in ['crest','corr','mono_loss','body_mono','body_stereo','body_side_mid','high_stereo','fund_mono']:
            r[key+'_delta']=r[key]-a[key]
    return result
if __name__=='__main__':
    matrix=[]
    for n in range(1,17):
        matrix.append((48000,n,.75,.75,.9,1,'saw',0))
    for r,d,b,notes,w in itertools.product((44100,48000,96000),(.25,.75,1),(.75,),(1,8),('saw',)):
        matrix.append((r,16,d,b,.9,notes,w,0))
    for d in (0,.12,.25,.75,1):
        matrix.append((48000,16,d,1,.9,4,'saw',.5))
    for d,b,notes,w in itertools.product((0,.75,1),(.75,),(1,8),('pulse',)):
        matrix.append((48000,16,d,b,.9,notes,w,0))
    for d,b,wid in ((.75,0,.9),(.75,.75,0),(.75,1,.9),(0,.75,.9)):
        matrix.append((48000,16,d,b,wid,1,'saw',0))
    matrix=list(dict.fromkeys(matrix))
    with open('energy-balance.csv','w',newline='') as out:
        writer=None
        for idx,row in enumerate(matrix):
            result=run(*row,idx)
            if writer is None:writer=csv.DictWriter(out,fieldnames=result[0].keys());writer.writeheader()
            writer.writerows(result);out.flush();print(idx,row,flush=True)
