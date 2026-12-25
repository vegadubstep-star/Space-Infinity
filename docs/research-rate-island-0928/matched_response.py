"""Stationary, analytic low-rate linear SVF response approximation only.
Map exact high-rate poles and fit a causal numerator with declared delay.
No nonlinear, moving controls, state-transition or CPU claim."""
import numpy as np
import csv,pathlib
from scipy.signal import ss2tf, freqz
p=pathlib.Path(__file__).resolve().parent
def svf(rate,fc,d):
    g=np.tan(np.pi*fc/rate);q=1/(1+g*(g+d))
    # band=q*z1-g*q*z2+g*q*x, low=z2+g*band
    c=np.array([g*q,1-g*g*q]);D=g*g*q
    A=np.array([[2*q-1,-2*g*q],[2*g*q,1-2*g*g*q]])
    B=np.array([[2*g*q],[2*g*g*q]])
    b,a=ss2tf(A,B,c[None,:],np.array([[D]]))
    return b[0],a,np.linalg.eigvals(A)
def system(rate,fc,res,mode):
    b,a,poles=svf(rate,fc,float(np.float32(1.4142)-np.float32(res)*np.float32(1.34)))
    if mode==4:
        b2,a2,p2=svf(rate,fc,float(np.float32(1.4142)))
        b,a,poles=np.convolve(b,b2),np.convolve(a,a2),np.r_[poles,p2]
    return b,a,poles
def response(b,a,w):
    return freqz(b,a,worN=w)[1]
def metrics(h,ref,mask):
    e=h-ref
    return dict(relative_l2_db=20*np.log10(max(np.linalg.norm(e[mask])/np.linalg.norm(ref[mask]),1e-20)),
                worst_absolute=abs(e[mask]).max(),
                worst_relative_db=20*np.log10(max((abs(e[mask])/np.maximum(abs(ref[mask]),1e-6)).max(),1e-20)),
                worst_mag_delta_db=np.max(np.abs(20*np.log10(np.maximum(abs(h[mask]),1e-8)/np.maximum(abs(ref[mask]),1e-8)))))
rows=[]
for host in (48000,96000):
 for fac in (1,2):
  rate=host*fac;high=host*4
  # Include complete host band (Nyquist) for validation. Fit a shifted dense grid
  # that excludes exact Nyquist because a real causal response has real Nyquist.
  # Candidate 1x cannot have an arbitrary complex phase there, important failure.
  maxw=np.pi/fac; w=(np.arange(2048)+.5)*maxw/2048; wv=np.linspace(0,maxw,3001)
  for fc in (100,500,1500,5000,10000,17000):
   for res in (.1,.68,.9):
    for mode in (1,4):
     bh,ah,poles=system(high,fc,res,mode)
     bc,ac,_=system(rate,fc,res,mode)
     ref=response(bh,ah,w*rate/high);refv=response(bh,ah,wv*rate/high)
     basic=response(bc,ac,wv)
     mask=wv<=maxw*.94
     # exact discrete-time pole mapping for high-rate state transitions every q samples
     a=np.poly(poles**(4//fac)).real
     den=np.polynomial.polynomial.polyval(np.exp(-1j*w),a)
     weight=1/np.maximum(np.abs(ref),1e-3)
     base=metrics(basic,refv,mask)
     for taps,delay in ((5,2),(9,4),(17,8),(33,16)):
      V=np.exp(-1j*w[:,None]*np.arange(taps)[None,:])
      H=ref*den*np.exp(-1j*w*delay)
      # Solve in response space for fixed poles. Tikhonov tiny ridge to limit
      # underdetermination on the 2x half-band fit; no dynamic stability claim.
      M=V*(weight/np.maximum(abs(den),1e-8))[:,None]
      y=H*(weight/np.maximum(abs(den),1e-8))
      J=np.vstack([M.real,M.imag,np.eye(taps)*1e-6]);z=np.r_[y.real,y.imag,np.zeros(taps)]
      b=np.linalg.lstsq(J,z,rcond=1e-12)[0]
      out=response(b,a,wv)*np.exp(1j*wv*delay)
      row=dict(host=host,candidate_rate=fac,cutoff=fc,res=res,mode=mode,taps=taps,delay_candidate_samples=delay,
          pole_radius=float(np.max(abs(poles**(4//fac)))),max_numerator=float(np.max(abs(b))),
          **{'basic_'+k:v for k,v in base.items()},**{'matched_'+k:v for k,v in metrics(out,refv,mask).items()},
          **{'full_'+k:v for k,v in metrics(out,refv,np.ones_like(mask)).items()})
      rows.append(row)
with (p/'matched-response.csv').open('w',newline='') as f:
 writer=csv.DictWriter(f,list(rows[0]));writer.writeheader();writer.writerows(rows)
print('rows',len(rows))
