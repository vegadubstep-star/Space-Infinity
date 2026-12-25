"""Model only: same 4x synthetic two-oscillator, 16 taps each, into actual isolated filter equations.
Offline aligned FIR rate splitting; no actual plugin/CPU/subjective claim."""
import numpy as np
from scipy.signal import firwin, resample_poly
import ctypes as C
import csv, pathlib, time
p=pathlib.Path(__file__).resolve().parent
lib=C.CDLL(str(p/'circuit.so'))
fptr=np.ctypeslib.ndpointer(dtype=np.float32,flags='C_CONTIGUOUS')
lib.circuit.argtypes=[fptr,fptr,fptr,fptr,fptr,C.c_size_t,C.c_double,C.c_int,C.c_float]
lib.circuit.restype=None
def f32(a):return np.ascontiguousarray(a,dtype=np.float32)
def dec(x,q):
    if q==1:return x
    # Same conservative 0.94*destination Nyquist cutoff for reference and each boundary.
    # 257*q+1 linear phase taps (128.5 destination samples latency if causal).
    h=firwin(256*q+1,.94/q,window=('kaiser',10.0))
    return f32(resample_poly(x,1,q,axis=0,window=h,padtype='constant'))
def blep(t,d):
    t=t%1
    return np.where(t<d,2*t/d-(t/d)**2-1,np.where(t>1-d,((t-1)/d)**2+2*(t-1)/d+1,0))
def source(rate,f,moving,shape):
    n=rate; t=np.arange(n)/rate
    # Distinct deterministic phases and stereo spread; full 16 positive taps per oscillator.
    spread=np.linspace(-1,1,16)
    weights=np.ones(16)/16
    y=np.zeros((n,2))
    for osc in range(2):
        for i,s in enumerate(spread):
            base=f*(1 if osc==0 else 1.003)
            cents=(22+10*np.sin(2*np.pi*11*t)) if moving else 22
            step=base*2**(cents*s/1200)/rate
            phase=(np.cumsum(np.broadcast_to(step,(n,)))+.071*i+.29*osc)%1
            if shape=='plain':
                x=2*phase-1-blep(phase,step)
            elif shape=='warp':
                # Mathematical mirror and moving split PWM of a bandlimited saw.
                # This is intentionally not the production warp implementation.
                amount=.55+.30*np.sin(2*np.pi*(101 if moving else 0)*t+.8)
                if osc==0: wp=np.where(phase<.5,phase*(1+amount),phase*(1-amount)+amount)
                else:
                    split=.5-.4*amount
                    wp=np.where(phase<split,.5*phase/split,.5+.5*(phase-split)/(1-split))
                d=np.minimum(.49,step*np.where(osc==0,1+amount,.5/(.5-.4*amount)))
                x=2*wp-1-blep(wp,d)
            else:
                offset=(.12+.07*np.sin(2*np.pi*17*t))*np.sin(2*np.pi*base*(1 if osc==0 else .501)*t)
                wp=(phase+offset)%1
                d=np.clip(np.abs(np.gradient(np.unwrap(2*np.pi*wp))/(2*np.pi)),1.e-7,.49)
                x=2*wp-1-blep(wp,d)
            y[:,0]+=.7*weights[i]*(1-.65*s)*x
            y[:,1]+=.7*weights[i]*(1+.65*s)*x
    return f32(y)
def controls(rate,moving,cutoff):
    t=np.arange(rate)/rate
    c=cutoff*(2**(.75*np.sin(2*np.pi*101*t)) if moving else np.ones_like(t))
    r=.68+.18*np.sin(2*np.pi*13*t) if moving else np.full_like(t,.68)
    # Same time-domain gain history; 12 ms onset, varying sustained amplitude and 60 ms tail.
    e=np.minimum(1,t/.012)*np.clip((1-t)/.06,0,1)
    if moving:e*=.8+.2*np.sin(2*np.pi*17*t)
    return f32(c),f32(r),f32(e)
def filt(x,host,factor,moving,cut,mode):
    c,r,e=controls(host*factor,moving,cut)
    y=np.empty_like(x)
    s=time.perf_counter()
    lib.circuit(x,c,r,e,y,len(x),host*factor,mode,1.7)
    return y,1000*(time.perf_counter()-s)
def db(a):return float(20*np.log10(max(float(a),1e-20)))
def rms(x):return np.sqrt(np.mean(np.square(x.astype(np.float64))))
def bands(x,host):
    x=x[host//8:7*host//8];w=np.hanning(len(x))
    X=np.fft.rfft(x*w[:,None],axis=0)
    f=np.fft.rfftfreq(len(x),1/host)
    return [db(np.sqrt(np.sum(np.abs(X[(f>=lo)&(f<hi)])**2)/(np.sum(w*w)*len(x)))) for lo,hi in [(80,500),(500,2000),(2000,8000),(8000,16000),(16000,min(host/2,24000)),(24000,host/2+1)]]
if __name__ == "__main__":
 rows=[]
 for host in (48000,96000):
  for f in (443,1759):
   for shape in ('plain','warp','fm'):
    for moving in (False,True):
     src=source(host*4,f,moving,shape)
     inputs={q:dec(src,4//q) for q in (1,2,4)}
     # High cutoff explores the nonlinear/intermodulation and bilinear warping limits.
     for cut in (1500,10000):
      for mode in (1,4,5,6):
       refhi,ref_time=filt(inputs[4],host,4,moving,cut,mode)
       ref=dec(refhi,4)
       a=ref[host//8:7*host//8]; br=bands(ref,host)
       for fac in (1,2):
        y,t=filt(inputs[fac],host,fac,moving,cut,mode); y=dec(y,fac)
        b=y[host//8:7*host//8]; by=bands(y,host)
        row=dict(host=host,pitch=f,source=shape,moving=int(moving),cutoff=cut,mode=mode,candidate_rate=fac,
          relative_error_db=db(rms(a-b)/max(rms(a),1e-20)),rms_change_db=db(rms(b)/max(rms(a),1e-20)),
          mono_change_db=db(rms(b.mean(axis=1))/max(rms(a.mean(axis=1)),1e-20)),
          reference_max_step=float(np.max(np.abs(np.diff(ref,axis=0)))),candidate_max_step=float(np.max(np.abs(np.diff(y,axis=0)))),
          onset_relative_error_db=db(rms(ref[:host//20]-y[:host//20])/max(rms(ref[:host//20]),1e-20)),
          tail_relative_error_db=db(rms(ref[-host//20:]-y[-host//20:])/max(rms(ref[-host//20:]),1e-20)),
          isolated_reference_filter_ms=ref_time,isolated_candidate_filter_ms=t)
        for k,v1,v2 in zip(('80_500','500_2k','2_8k','8_16k','16_24k','24_nyq'),br,by):
         row[k+'_ref_db']=v1;row[k+'_candidate_db']=v2;row[k+'_delta_db']=v2-v1
        rows.append(row)
     print(host,f,shape,moving,'complete',flush=True)
 with (p/'island.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,list(rows[0]));w.writeheader();w.writerows(rows)
 print('rows',len(rows))
