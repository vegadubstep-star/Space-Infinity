"""Source-only exploratory mip fidelity test. NOT integrated or instrumented engine.
Triangle frame0 and shape37 frames 0,.5 reconstructed from exact authored formulas
(NumPy double instead of JUCE float); linear 512-entry interpolation, coherent 1s.
Compare current octave/linear LOD and candidate dense mip crossfade to original
source harmonics (pre-interpolation). No assertion of real processor performance.
"""
import csv, math, pathlib, numpy as np
OUT=pathlib.Path(__file__).with_name("mip-variable-float.csv")
old_caps=[256,128,64,32,16,8,4,2,1]
dense_caps=[256,203,161,128,101,80,64,50,40,32,25,20,16,12,10,8,6,5,4,3,2,1]
half_caps=[256,181,128,90,64,45,32,22,16,11,8,5,4,3,2,1]
def src(shape,morph):
    t=np.arange(512)/512
    if shape==3: y=4*abs(t-.5)-1
    else:
        h=np.arange(1,65)
        a=(np.where(h%2==1,1.,-1.)/(h*h) if shape==37 else np.where(h%4==0,-3.,1.)/h)*np.exp(-h*.05*morph)
        y=np.sin(2*np.pi*t[:,None]*h)@a
    y-=y.mean()
    return y/max(abs(y))
def banks(source,caps,size=512):
    ft=np.fft.rfft(source)
    if size!=512:ft[-1]*=.5
    return [np.fft.irfft(np.r_[ft[:n+1],np.zeros(size//2-n)],size)*(size/512) for n in caps]
def sample(table,phase):
    x=phase*len(table)
    i=x.astype(int)
    frac=x-i
    return table[i&(len(table)-1)]+frac*(table[(i+1)&(len(table)-1)]-table[i&(len(table)-1)])
def cubic(table,phase):
    x=phase*len(table)
    i=x.astype(int)
    f=x-i
    a,b,c,d=(table[(i+j)&(len(table)-1)] for j in (-1,0,1,2))
    return b + .5*f*((c-a)+f*((2*a-5*b+4*c-d)+f*(3*(b-c)+d-a)))
def current_lod(step):
    lod=np.clip(np.log2(max(1,step*1024)),0,8)
    lo=int(lod)
    return lo,min(lo+1,8),lod-lo
def delayed(step,start=.40,end=.48):
    lod=np.clip(np.log2(max(1,step*1024)),0,8)
    lo=int(lod);hi=min(lo+1,8)
    # Keep the upper octave when safe; use same banks with narrower
    # continuous crossfade reaching lower before .48 of sample rate.
    t=np.clip((step*old_caps[lo]-start)/(end-start),0.,1.) if hi!=lo else 0.
    return lo,hi,float(t*t*(3-2*t))
def capped_lod(step,caps):
    hsafe=.48/step
    upper=322.
    for j,cut in enumerate(caps[:-1]):
        if hsafe>=cut:
            # Log interval, upper mip full only at previous cutoff,
            # and lower mip full before upper violates guard.
            weight=np.clip(math.log(upper/hsafe)/math.log(upper/cut),0.,1.)
            return j,j+1,weight
        upper=cut
    return len(caps)-1,len(caps)-1,0.
def dense_lod(step):return capped_lod(step,dense_caps)
def half_lod(step):return capped_lod(step,half_caps)
def quintic(table,phase):
    x=phase*len(table);i=x.astype(int);f=x-i
    # 6 point Lagrange, around the exact adjacent pair; direct
    # weights for the reference only, not proposed real-time code.
    result=np.zeros_like(f)
    for j in (-2,-1,0,1,2,3):
        w=np.ones_like(f)
        for k in (-2,-1,0,1,2,3):
            if j!=k:w*=((f-k)/(j-k))
        result+=table[(i+j)&(len(table)-1)]*w
    return result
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

# Compare variable-sized tables, generated from the exact original spectrum.
# No resynthesis, no additional harmonics, no phase change.
def sized_banks(source,caps,mult,shape,minsize,maxsize):
    spectrum=np.fft.rfft(source)
    support=256 if shape==3 else 64
    sizes=[]; tables=[]
    for cap in caps:
        n=min(cap,support)
        size=max(minsize,min(maxsize,1<<int(math.ceil(math.log2(n*mult)))))
        # Original Nyquist bin is a real cosine amplitude, halve when moving
        # it to an ordinary complex harmonic in a larger IFFT.
        coeff=spectrum.copy()
        if size!=512: coeff[-1]*=.5
        coeff=coeff[:n+1]
        table=np.fft.irfft(np.r_[coeff,np.zeros(size//2-n)],size)*(size/512)
        sizes.append(size);tables.append(table)
    return tables,sizes

def six_float(table,phase):
    data=table.astype(np.float32); x=phase*len(table); i=x.astype(int); t=(x-i).astype(np.float32)-np.float32(.5); z=t*t
    a,b,c,d,e,f=(data[(i+j)&(len(table)-1)] for j in (-2,-1,0,1,2,3))
    k0=(z-2.25)*(z-6.25)/12
    k1=-(z-.25)*(z-6.25)/8
    k2=(z-.25)*(z-2.25)/24
    return (0.5*((c+d)*k0+(b+e)*k1+(a+f)*k2+t*((d-c)*2*k0+(e-b)*(2/3)*k1+(f-a)*.4*k2))).astype(np.float32)
def linear_float(table,phase):
    tab=table.astype(np.float32); x=phase*len(tab); i=x.astype(int); frac=(x-i).astype(np.float32)
    a=tab[i&(len(tab)-1)];b=tab[(i+1)&(len(tab)-1)]
    return a+(b-a)*frac

import subprocess, tempfile
OUT=pathlib.Path(__file__).with_name("compact-compiled-check.csv")
exe=pathlib.Path(__import__("sys").argv[1]).resolve()
rows=[]
for shape,morph in ((3,0),(37,0),(37,.5),(40,0),(40,.5)):
    source=src(shape,morph)
    old=banks(source,old_caps);new=banks(source,half_caps)
    with tempfile.NamedTemporaryFile() as tmp:
        np.asarray(new,dtype=np.float32).tofile(tmp.name)
        for sr in (44100,48000,96000):
            for f in (113,223,443,881,1759,3523,7039):
                y0,_=render(sr,f,old,current_lod,linear_float)
                y1=np.frombuffer(subprocess.check_output([str(exe),str(sr),str(f),tmp.name]),dtype=np.float32)
                assert len(y1)==sr
                old_result=measure(y0,sr,f,np.fft.rfft(source))
                new_result=measure(y1,sr,f,np.fft.rfft(source))
                rows.append((shape,morph,sr,f,*old_result,*new_result,old_result[0]-new_result[0]))
with OUT.open("w",newline="") as f:
    w=csv.writer(f);w.writerow(("shape","morph","rate","f0","old_nonharmonic","old_amp_error","old_harmonic_rms","old_worst_attenuation","old_count","new_nonharmonic","new_amp_error","new_harmonic_rms","new_worst_attenuation","new_count","nonharmonic_improvement"));w.writerows(rows)
a=np.array(rows); print("compiled",len(a),"worst old/new nonharmonic",max(a[:,4]),max(a[:,9]),"min delta",min(a[:,-1]),"amplitude improvements",sum(a[:,10]<a[:,5]))
