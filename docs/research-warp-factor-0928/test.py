import numpy as np, csv, time
from scipy.signal import resample_poly
from scipy.fft import rfft, irfft
from scipy.interpolate import CubicSpline
from pathlib import Path
out=Path(__file__).parent
caps=np.array([256,181,128,90,64,45,32,22,16,11,8,5,4,3,2,1])
sizes=np.array([max(64,min(4096,2**int(np.ceil(np.log2(16*h))))) for h in caps])
# Match known native quality cutoff guard .48; avoid early fading in-band harmonics:
# active tier at H, transition from larger tier when its highest harmonic reaches .48 fs.
def coeff(mode,a,h):
    a=np.asarray(a)[...,None]; k=np.arange(1,h+1); w=2j*np.pi*k
    if mode=='mirror':
        s=.5; A=2*(1+a); B=2*(1-a); dc=a[...,0]/2
    else:
        s=.5+.45*a; A=1/s; B=1/(1-s); dc=.5-s[...,0]
    c=-2/w+(A-B)*(1-np.exp(-w*s))/w**2
    return dc,c
def banks(mode,M):
    a=np.linspace(0,1,M)
    b=[]
    for h,N in zip(caps,sizes):
        dc,c=coeff(mode,a,h)
        spec=np.zeros((M,N//2+1),complex)
        spec[:,0]=dc*N; spec[:,1:h+1]=c*N
        b.append(irfft(spec,n=N,axis=-1).astype(np.float32))
    return b
def lag6(table,x,idx):
    # 6-point polynomial interpolation around floor, same continuous values at wrap.
    N=table.shape[1]; p=x*N; q=p.astype(int); u=p-q; z=np.zeros_like(x)
    for j in range(-2,4):
        w=np.ones_like(x)
        for k in range(-2,4):
            if k!=j:w*= (u-k)/(j-k)
        z+=w*table[idx,(q+j)%N]
    return z
def read(b,x,a,step,M,order=1):
    # static pitch per fixture, current source-only band choice; explicitly not moving rate support
    allowed=.48/step
    j=np.searchsorted(-caps,-allowed,side='left')
    j=int(np.clip(j,0,len(caps)-1))
    # Transition from current highest safe cap down to next tier, only in last 12.5% of interval.
    blend=0.
    if j<len(caps)-1:
        blend=np.clip((caps[j]/allowed-.875)/.125,0,1)
    p=np.clip(a,0,1)*(M-1); idx=np.minimum(p.astype(int),M-2); u=p-idx
    def tap(t):
        if order==1:
            y0=lag6(t,x,idx); y1=lag6(t,x,idx+1)
            return y0+(y1-y0)*u
        # cubic parameter interpolation with one-sided four-node support near bounds.
        i=np.clip(idx-1,0,M-4); v=p-i; z=np.zeros_like(x)
        for n in range(4):
            w=np.ones_like(x)
            for k in range(4):
                if k!=n:w*= (v-k)/(n-k)
            z+=w*lag6(t,x,i+n)
        return z
    return (1-blend)*tap(b[j])+blend*tap(b[min(j+1,len(caps)-1)]),j,blend
def db(x): return 10*np.log10(max(1e-300,x))
def stationary(mode,b,M,order,rate,f,a):
    # 1 s coherent tones, compare all harmonics to exact same tier blend, not an unjustified ideal all-harmonic claim.
    n=rate; x=(np.arange(n,dtype=float)*f/rate)%1
    y,j,v=read(b,x,np.full(n,a),f/rate,M,order)
    A=2*rfft(y)/n
    dc0,c0=coeff(mode,a,caps[j]); dc1,c1=coeff(mode,a,caps[min(j+1,len(caps)-1)])
    c0=c0.reshape(-1); c1=c1.reshape(-1); c=c0*(1-v); c[:len(c1)]+=v*c1
    ids=np.arange(1,len(c)+1)*f
    actual=A[ids]/2; e=np.linalg.norm(actual-c)/max(1e-30,np.linalg.norm(c))
    mask=np.ones(len(A),bool); mask[0]=False;mask[ids]=False
    alias=db(np.sum(np.abs(A[mask])**2)/max(1e-30,abs(A[f])**2))
    lo=min(11,len(c)); magerr=max(abs(20*np.log10(np.maximum(1e-30,abs(actual[:lo]))/np.maximum(1e-30,abs(c[:lo])))))
    return alias,20*np.log10(max(1e-30,e)),magerr, j,v
def raw(mode,x,a):
    if mode=='mirror':g=np.where(x<.5,x*(1+a),.5*(1+a)+(x-.5)*(1-a))
    else:
        s=.5+.45*a; g=np.where(x<s,.5*x/s,.5+.5*(x-s)/(1-s))
    return 2*g-1
def moving_ref(mode,f,m,rate,R,n):
    # Oversampled half-sample midpoint pairs then zero-phase FFT band selection;
    # estimate convergence explicitly via two independent rates. Periodic 1 s coherent.
    t=(np.arange(n*R,dtype=float)+.5)/(rate*R)
    a=.5+.44*np.sin(2*np.pi*m*t)
    phase=(t*f)%1
    # Subtract the exactly known discontinuous plain saw; the continuous
    # correction has only derivative jumps. Restore the exact saw spectrum
    # after high-rate analysis rather than treating point-sample folds as reference.
    y=raw(mode,phase,a)-(2*phase-1)
    sp=rfft(y)/len(y); k=np.arange(n//2+1); sp=sp[:len(k)]*np.exp(-1j*np.pi*k/(rate*R))
    harmonic=np.arange(1,(len(k)-1)//f+1)
    sp[harmonic*f]+=-2/(2j*np.pi*harmonic)
    # smooth guard band, identical spectral response applied to model below
    win=np.clip((.48-k/rate)/.06,0,1);win=.5-.5*np.cos(np.pi*win)
    return irfft(sp*win*n,n=n),win
def run():
    print('sizes',sizes,'total',sum(sizes),flush=True)
    rows=[]
    modes=['mirror','pwm']
    grids=[17,33,65,129]
    for mode in modes:
        for M in grids:
            b=banks(mode,M)
            for order in [1,3]:
                for rate in [44100,48000,96000]:
                    for f in [440,881,1759]:
                        for a in [.031,.237,.513,.751,.937]:
                            rows.append((mode,M,order,rate,f,a,*stationary(mode,b,M,order,rate,f,a)))
            print(mode,M,len(rows),flush=True)
    with open(out/'stationary.csv','w') as fp:
        w=csv.writer(fp); w.writerow('mode grid order rate freq amount nonharmonic_dbc complex_harmonic_error_db first11_max_db tier blend'.split());w.writerows(rows)
    # Time-varying phase source. Compare against converging high-rate reference;
    # isolate parameter interpolation error separately from tier cutoff and model limitations.
    rows=[]
    rate=48000;n=rate;t=np.arange(n)/rate
    for mode in modes:
        dense=banks(mode,257)
        for f in [443,881,1759]:
            for m in [1,17,101,701]:
                ref1,win=moving_ref(mode,f,m,rate,32,n)
                ref2,_=moving_ref(mode,f,m,rate,64,n)
                denom=np.mean(ref2**2); conv=db(np.mean((ref2-ref1)**2)/denom)
                a=.5+.44*np.sin(2*np.pi*m*t);x=(t*f)%1
                yd,*_=read(dense,x,a,f/rate,257,3); yd=irfft(rfft(yd)*win,n=n)
                for M in [33,65,129]:
                    b=banks(mode,M)
                    for order in [1,3]:
                        y,*_=read(b,x,a,f/rate,M,order); y=irfft(rfft(y)*win,n=n)
                        rows.append((mode,f,m,M,order,conv,db(np.mean((y-yd)**2)/np.mean(yd**2)),db(np.mean((y-ref2)**2)/denom),db(np.mean((yd-ref2)**2)/denom)))
                print('moving',mode,f,m,conv,flush=True)
    with open(out/'moving.csv','w') as fp:
        w=csv.writer(fp);w.writerow('mode freq modulation grid order ref32_vs64_db grid_vs_dense_db candidate_vs_reference_db dense_vs_reference_db'.split());w.writerows(rows)
if __name__=='__main__':run()
