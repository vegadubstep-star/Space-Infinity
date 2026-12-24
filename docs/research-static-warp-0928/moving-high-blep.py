"""Source model only: 1s coherent moving warp, no audio output.
Reference uses a 32x oversampled continuous mathematical saw and numerical
clean impulse at its proper host-rate timescale (zero phase FFT decimation).
Reference itself has finite oversampling residual; not actual legacy plugin.
"""
import numpy as np,csv
from scipy.signal import fftconvolve
sr=48000;q=32;res=256;radius=24
u=np.arange(-radius*res,radius*res+1)/res
window=.35875+.48829*np.cos(np.pi*u/radius)+.14128*np.cos(2*np.pi*u/radius)+.01168*np.cos(3*np.pi*u/radius)
h=.84*np.sinc(.84*u)*window
k=np.arange(-63,64);h=fftconvolve(h,(64-np.abs(k))/64**2,'same')
h=h/h.sum()
hh=h[len(h)//2:];tail=np.zeros(len(hh));tail[:-1]=-np.cumsum(((hh[:-1]+hh[1:])*.5)[::-1])[::-1]
tail[0]=-.5
ramp=np.zeros(len(tail));ramp[:-1]=-np.cumsum(((tail[:-1]+tail[1:])*.5/res)[::-1])[::-1]
def periodic(p,inc,table,odd=False):
    inc=np.maximum(np.abs(inc),1e-20)
    out=np.zeros_like(p)
    for j in range(1+int(radius*np.max(inc))):
        out+=np.interp((p+j)/inc*res,np.arange(len(table)),table,right=0)- (1 if odd else -1)*np.interp((1-p+j)/inc*res,np.arange(len(table)),table,right=0)
    return out
hf=np.fft.rfftfreq(sr*q)
# Impulse frequency responses sampled at the high-rate steps. Truncate at
# host Nyquist before decimation; clean shaping strongly rejects its vicinity.
hhq=h[::res//q];hhq=hhq/hhq.sum()
hpadded=np.zeros(sr*q);n=len(hhq)//2;hpadded[:n+1]=hhq[n:];hpadded[-n:]=hhq[:n]
H=np.fft.rfft(hpadded).real
H[sr//2+1:]=0;H[sr//2]*=.5
def shape(t,f,mod,mode):
    p=np.mod(t*f,1);a=.5+.44*np.sin(2*np.pi*mod*t)
    s=.5 if mode==2 else .5+.45*a
    pivot=.5*(1+a) if mode==2 else .5
    y=np.where(p<s,2*pivot*p/s-1,2*(pivot+(1-pivot)*(p-s)/(1-s))-1)
    return y,p,a,s,pivot
lo=np.arange(sr)/sr;hi=np.arange(sr*q)/(sr*q)
rows=[]
for f in (443,881,1759):
 for mod in (1,17,101,701):
  for mode in (2,3):
    ref,p_high,*_=shape(hi,f,mod,mode)
    # Exact constant -2 jump at wrap. High-rate polynomial step correction
    # reduces numerical sampling error in the reference, not the candidate.
    delta=f/(sr*q)
    a=p_high<delta;b=p_high>1-delta
    t=p_high[a]/delta;ref[a]-=2*t-t*t-1
    t=(p_high[b]-1)/delta;ref[b]-=t*t+2*t+1
    basis=np.fft.rfft(ref)*H
    ref=np.fft.irfft(basis,n=sr*q)[::q]
    x,p,a,s,pivot=shape(lo,f,mod,mode)
    inc=f/sr
    m1=2*pivot/s;m2=2*(1-pivot)/(1-s);d=m2-m1
    step=-2*periodic(p,np.full_like(p,inc),tail,True)
    base=periodic(p,np.full_like(p,inc),ramp)
    p2=np.mod(p-s,1)
    frozen=x+step+d*inc*(periodic(p2,np.full_like(p,inc),ramp)-base)
    # For the moving PWM pivot use local crossing speed for the slope
    # correction. This remains approximate over support (not exact event tracking).
    rel=inc-(.45*.44*2*np.pi*mod/sr*np.cos(2*np.pi*mod*lo) if mode==3 else 0)
    local=x+step+d*(np.abs(rel)*periodic(p2,np.broadcast_to(np.abs(rel),p.shape),ramp)-inc*base)
    def err(y):return 20*np.log10(np.linalg.norm(y-ref)/np.linalg.norm(ref))
    rows.append((f,mod,mode,err(x),err(frozen),err(local),float(np.min(rel)),float(np.max(rel))))
    print(rows[-1],flush=True)
with open('moving-warp-high-blep-metrics.csv','w',newline='') as fp:
 w=csv.writer(fp);w.writerow(['freq','warp_lfo_hz','mode','naive_error_db','frozen_error_db','local_speed_error_db','min_relative_increment','max_relative_increment']);w.writerows(rows)
