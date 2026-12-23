"""Source-only exploratory mip fidelity test. NOT integrated or instrumented engine.
Triangle frame0 and shape37 frames 0,.5 reconstructed from exact authored formulas
(NumPy double instead of JUCE float); linear 512-entry interpolation, coherent 1s.
Compare current octave/linear LOD and candidate dense mip crossfade to original
source harmonics (pre-interpolation). No assertion of real processor performance.
"""
import csv, math, pathlib, numpy as np
OUT=pathlib.Path(__file__).with_name("native-mip-study.csv")
old_caps=[256,128,64,32,16,8,4,2,1]
dense_caps=[256,203,161,128,101,80,64,50,40,32,25,20,16,12,10,8,6,5,4,3,2,1]
def src(shape,morph):
    t=np.arange(512)/512
    if shape==3: y=4*abs(t-.5)-1
    else:
        h=np.arange(1,65)
        a=np.where(h%2==1,1.,-1.)/(h*h)*np.exp(-h*.05*morph)
        y=np.sin(2*np.pi*t[:,None]*h)@a
    y-=y.mean()
    return y/max(abs(y))
def banks(source,caps):
    ft=np.fft.rfft(source)
    return [np.fft.irfft(np.r_[ft[:n+1],np.zeros(len(ft)-n-1)],512) for n in caps]
def sample(table,phase):
    x=phase*512
    i=x.astype(int)
    frac=x-i
    return table[i&511]+frac*(table[(i+1)&511]-table[i&511])
def cubic(table,phase):
    x=phase*512
    i=x.astype(int)
    f=x-i
    a,b,c,d=(table[(i+j)&511] for j in (-1,0,1,2))
    return b + .5*f*((c-a)+f*((2*a-5*b+4*c-d)+f*(3*(b-c)+d-a)))
def current_lod(step):
    lod=np.clip(np.log2(max(1,step*1024)),0,8)
    lo=int(lod)
    return lo,min(lo+1,8),lod-lo
def dense_lod(step):
    hsafe=.48/step
    upper=322.
    for j,cut in enumerate(dense_caps[:-1]):
        if hsafe>=cut:
            # Log interval, upper mip full only at previous cutoff,
            # and lower mip full before upper violates guard.
            weight=np.clip(math.log(upper/hsafe)/math.log(upper/cut),0.,1.)
            return j,j+1,weight
        upper=cut
    return len(dense_caps)-1,len(dense_caps)-1,0.
def render(sr,f,tables,lod_fn,sample_fn):
    step=f/sr
    phase=np.remainder(np.arange(sr,dtype=float)*step,1.)
    j,k,w=lod_fn(step)
    a=sample_fn(tables[j],phase)
    return a+w*(sample_fn(tables[k],phase)-a),(j,k,w)
def measure(y,sr,f,srcfft):
    p=abs(np.fft.rfft(y))**2
    harmonic=np.arange(1,len(p)//f+1)*f
    harmonic=harmonic[harmonic<len(p)]
    mask=np.ones(len(p),bool);mask[0]=False;mask[harmonic]=False
    alias=10*np.log10(max(1.e-30,p[mask].sum()/p[1:].sum()))
    deltas=[]; weight=[]; amplitudes=[]
    for n,hz in enumerate(harmonic,1):
        if n>=len(srcfft) or hz>.35*sr:break
        db=20*np.log10(max(1.e-15,abs(srcfft[n])/abs(srcfft[1])))
        if db<-80:continue
        actual=10*np.log10(max(1.e-30,p[hz]/p[f]))
        deltas.append(actual-db);weight.append(10**(db/10));amplitudes.append((10**(actual/20),10**(db/20)))
    err=np.array(deltas)
    amps=np.asarray(amplitudes)
    # Relative RMS harmonic magnitude error, weighted in linear amplitude
    # so deletion of a -60dBc line does not dominate a dB mean.
    amp_rms=20*np.log10(max(1.e-15,np.linalg.norm(amps[:,0]-amps[:,1])/np.linalg.norm(amps[:,1])))
    return alias,amp_rms,float(np.sqrt(np.mean(err**2))),float(np.min(err)),len(err)
rows=[]
for shape,morph in ((3,0),(37,0),(37,.5)):
    source=src(shape,morph)
    original=banks(source,old_caps);dense=banks(source,dense_caps)
    for sr in (44100,48000,96000):
        for f in (113,223,443,881,1759,3523,7039):
            for mode,bs,fn,cp,interp in (("old",original,current_lod,old_caps,sample),("dense",dense,dense_lod,dense_caps,sample),("dense-cubic",dense,dense_lod,dense_caps,cubic)):
                y,(j,k,w)=render(sr,f,bs,fn,interp)
                rows.append((shape,morph,sr,f,mode,cp[j],cp[k],w,*measure(y,sr,f,np.fft.rfft(source))))
with OUT.open("w",newline="") as f:
    w=csv.writer(f);w.writerow(("shape","morph","rate","f0","mode","upper_harmonic","lower_harmonic","mix","nonharmonic_dbc","inband_amplitude_relative_error_db","inband_harmonic_rms_error_db","worst_attenuation_db","inband_count"));w.writerows(rows)
print(f"{len(rows)} source-only rows")
