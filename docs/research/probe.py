"""Isolated, latency-aligned 2x oscillator -> 4x note-circuit experiment.
NOT production JUCE, NOT a reason to reduce the 4x shipping quality.
Every tap is generated at the declared source rate; no omitted MIDI notes.
The 4x reference and reconstructed path share original ensemble geometry,
same phase trajectory, same 4x note envelope, filter and nonlinear colour
model. Symmetric FIR uses known latency, compensated offline. No audio-rate
inter-oscillator feedback and no actual built-in table assets in table model.
"""
import csv, math, pathlib, statistics as st
import numpy as np
from scipy import signal as sig
OUT=pathlib.Path(__file__).parent
FIR=sig.firwin(65,.5,window=('kaiser',9.0))
# Exact halfband zero coefficients, except center, using unity DC sum.
FIR[np.arange(65)%2==0]=0.;FIR[32]=.5
FIR[np.arange(65)%2==1]*=.5/FIR[np.arange(65)%2==1].sum()
assert np.isclose(FIR.sum(),1) and np.count_nonzero(FIR)==33
# 65 taps at 4x, 32 internal frames latency = 8 host samples. Compensation
# in offline output assumes synchronized envelope/control/MIDI timing; this
# must be designed in a causal renderer before any production proposal.
def position(t,n=16):
 if t in (7,8):return 0.
 x=1-min(t,n-1-t)/7
 return -x if t<8 else x
def blep(p,d):
 p=p.astype(np.float32);d=np.clip(d,1e-7,.49).astype(np.float32)
 lo=p<d;hi=p>1-d
 ret=np.zeros_like(p)
 a=p[lo]/d[lo];b=(p[hi]-1)/d[hi]
 ret[lo]=a+a-a*a-1;ret[hi]=b*b+b+b+1
 return ret
def saw(p,d):return (2*p-1).astype(np.float32)-blep(p,d)
def pulse(p,d):
 return np.where(p<.48,1.,-1.).astype(np.float32)+blep(p,d)-blep((p-.48)%1,d)
def wavetable(p,d):
 # Original synthetic harmonic-limited 512-sample saw bank; not actual
 # Space Infinity family 37 nor a quality regression test for its assets.
 raw=np.arange(512)/256-1;raw-=raw.mean();raw/=max(abs(raw))
 z=np.fft.rfft(raw)
 bank=[]
 for level in range(9):
  a=z.copy();a[(256>>level)+1:]=0;bank.append(np.fft.irfft(a,512).astype(np.float32))
 bank=np.asarray(bank)
 lod=np.clip(np.log2(d*1024).astype(np.float32),0,8)
 low=lod.astype(np.int32);m=lod-low
 t=p*512;i=t.astype(np.int64);q=(t-i).astype(np.float32);i&=511;j=(i+1)&511
 a=bank[low,i];b=bank[np.minimum(low+1,8),i]
 a=a+q*(bank[low,j]-a);b=b+q*(bank[np.minimum(low+1,8),j]-b)
 return (a+m*(b-a)).astype(np.float32)
def generate(kind,phase,step):
 return {'saw':saw,'pulse':pulse,'synthetic_mip':wavetable}[kind](phase,step)
def rms(x):return float(np.sqrt(np.mean(x*x,dtype=np.float64)))
def dbamp(x):return 20*np.log10(max(x,1e-30))
def pole(x,fc,fs):
 k=-np.expm1(-2*np.pi*fc/fs)
 return sig.lfilter([k],[1,-(1-k)],x,axis=0)
def circuit(x,fs,mode):
 if mode=='linear':return pole(x,12000,fs)
 # Independent nonlinear stress model: mild original-style rational
 # asymmetry plus DC state and smooth saturation, evaluated at 4x in both.
 v=x; t=np.clip(v,-4,4);sq=t*t;delta=sq*(.035-.095*t)/(1+.45*sq)
 colour=v+.65*(delta-pole(delta,10,fs)+.028*v)
 return np.tanh(1.3*pole(colour,12000,fs))/1.3
def note_setup(i,notes,duration,fs):
 # 8 played simultaneously; 24 overlapped notes use three chords and
 # long release. The last two chords retain older tails, no note culling.
 semitones=[0,3,7,10,12,15,19,22]
 if notes==24:
  group=i//8;start=group*.07;off=start+.09
 else:
  group=0;start=0.;off=duration*.75
 note=45+semitones[i%8]+group*2
 if notes==1:note=69
 t=np.arange(round(duration*fs))/fs
 env=np.where(t<start,0,np.minimum(1,np.maximum(0,(t-start)/.015)))
 env*=np.where(t<off,1,np.exp(-np.maximum(0,t-off)/.45))
 return t,env,note,start
def per_note(sr,notes,i,shape,motion,mode,duration):
 fs=4*sr;t,env,note,start=note_setup(i,notes,duration,fs)
 # Active tap clock follows the continuously integrated 4x reference;
 # reset at exact note-on for this research (all notes start on aligned
 # host frames). 2x evaluation at every other 4x phase timestamp.
 first=round(start*fs)
 f=440*2**((note-69)/12)
 m=np.full(t.shape,.75)
 if motion=='automated_detune':
  m=np.interp(t,[0,.045,.095,.155,.22,duration],[.75,.75,.15,1,.75,.75])
 if motion=='fast_pitch':
  f=f*(1+.4*np.sin(2*np.pi*113*t))
 w=np.array([.655/2 if j in (7,8) else .345/14 for j in range(16)])
 ref=np.zeros((len(t),2),dtype=np.float64);low=np.zeros(((len(t)+1)//2,2),dtype=np.float64)
 # Maintain original full 2 osc x 16 taps, captured in separate mid/side.
 for osc in (0,1):
  x=np.array([position(j) for j in range(16)])
  pan=x*(1.17-.17*np.abs(x));width=.9
  norm=(w.sum()/np.sqrt(w@w))**.65/np.sqrt(1+width*width*((w*w)@(pan*pan))/(w@w))
  for j in range(16):
   d=np.asarray(f*np.exp2(36*m*(.28+.72*m)*x[j]/1200)/fs)
   phase=0 if j in (7,8) else (-1 if osc else 1)*math.copysign(.16+.12*abs(x[j]),x[j])
   p=np.zeros_like(t);p[first:]=(phase+np.cumsum(d[first:]))%1
   # For the 2x oscillator, BLEP and mip bandwidth correspond to its
   # generation rate, NOT the downstream 4x rate. Adjacent summed
   # increment retains event/ramp pitch exactly at sampled timestamps.
   y=generate(shape,p,d);y[:first]=0
   prev=np.concatenate([d[:1],d[:-1]])
   y2=generate(shape,p[::2],(prev+d)[::2]);y2[:(first+1)//2]=0
   gain=norm*w[j]*.5
   for c,stereo in enumerate((1+width*pan[j],1-width*pan[j])):
    ref[:,c]+=y*gain*stereo;low[:,c]+=y2*gain*stereo
 reconstructed=sig.resample_poly(low,2,1,axis=0,window=FIR)[:len(t)]
 # The phase endpoints and envelope timing are intentionally identical.
 ref=circuit(ref,fs,mode)*env[:,None];reconstructed=circuit(reconstructed,fs,mode)*env[:,None]
 return ref,reconstructed
def spectral(z,sr):
 win=np.hanning(len(z));m=z.mean(axis=1);s=(z[:,0]-z[:,1])*.5
 p=abs(np.fft.rfft(m*win))**2;q=abs(np.fft.rfft(s*win))**2
 f=np.fft.rfftfreq(len(m),1/sr)
 total=max(p.sum(),1e-30)
 def band(lo,hi):return (f>=lo)&(f<hi)
 body=10*np.log10(max(p[band(120,800)].sum()/total,1e-30))
 air=10*np.log10(max(p[band(5000,20000)].sum()/total,1e-30))
 side=10*np.log10(max(q[band(120,500)].sum()/max(p[band(120,500)].sum(),1e-30),1e-30))
 return body,air,side,float(np.corrcoef(z.T)[0,1]),dbamp(np.max(abs(z))/rms(z))
def case(sr,notes,shape,motion,mode):
 duration=.30
 a=np.zeros((round(duration*sr*4),2));b=a.copy()
 for i in range(notes):
  x,y=per_note(sr,notes,i,shape,motion,mode,duration);a+=x;b+=y
 # Identical offline host-band downsampler, not the JUCE actual IIR stage.
 A=sig.resample_poly(a,1,4,axis=0,window=('kaiser',12))
 B=sig.resample_poly(b,1,4,axis=0,window=('kaiser',12))
 s=slice(round(.025*sr),round(.285*sr));R=rms(A[s]);r=rms(B[s]);gain=R/r
 diff=A-B*gain
 x=spectral(A[s],sr);y=spectral(B[s]*gain,sr)
 return dict(rate=sr,notes=notes,taps_per_osc=16,oscillators=2,shape=shape,motion=motion,circuit=mode,
  source_tap_evaluations_4x=32*notes*len(a),source_tap_evaluations_2x=32*notes*((len(a)+1)//2),
  rms_match_db=dbamp(gain),relative_null_db=dbamp(rms(diff[s])/R),
  max_abs_diff_norm_peak=float(np.max(abs(diff[s]))/np.max(abs(A[s]))),
  body_delta_db=y[0]-x[0],air_delta_db=y[1]-x[1],side_body_delta_db=y[2]-x[2],corr_delta=y[3]-x[3],crest_delta_db=y[4]-x[4],
  max_event_step_diff_norm_peak=float(np.max(abs(np.diff(diff,axis=0)))/np.max(abs(A))),
  high_rate_residual_db=dbamp(rms((a-b)[sr//10:-sr//10])/rms(a[sr//10:-sr//10])))
def main():
 rows=[]
 cases=[(sr,n,shape,'held',mode) for sr in [44100,48000,96000] for n in [1,8] for shape in ['saw','pulse','synthetic_mip'] for mode in ['linear','nonlinear']]
 cases += [(48000,n,shape,motion,'nonlinear') for n in [8,24] for shape in ['saw','pulse','synthetic_mip'] for motion in ['automated_detune','fast_pitch']]
 cases += [(48000,24,shape,'held','nonlinear') for shape in ['saw','pulse','synthetic_mip']]
 for params in cases:
  row=case(*params);rows.append(row)
  with open(OUT/'results.csv','w') as f:
   w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader();w.writerows(rows)
  print(params,round(row['relative_null_db'],2),round(row['body_delta_db'],3),round(row['air_delta_db'],3),flush=True)
 print('rows',len(rows))
 for kind in ['saw','pulse','synthetic_mip']:
  q=[r for r in rows if r['shape']==kind]
  print(kind,[(k,round(st.median(r[k] for r in q),4),round(min(r[k] for r in q),4),round(max(r[k] for r in q),4)) for k in ['relative_null_db','body_delta_db','air_delta_db','side_body_delta_db','crest_delta_db','high_rate_residual_db']])
if __name__=='__main__':main()
