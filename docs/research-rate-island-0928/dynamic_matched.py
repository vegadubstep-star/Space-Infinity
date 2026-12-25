"""Proof-of-concept moving linear 4x to 2x filter boundary.
Stationary fitted numerator/pole table; test actual time-varying direct form,
explicit 4 candidate-sample delay per stage, no claim of safe moving state."""
from island import *
from scipy.signal import freqz
from scipy.interpolate import RegularGridInterpolator
# Import only functions before the standalone stationary test.
exec((p/'matched_response.py').read_text().split('\nrows=[]')[0])
lib.matched.argtypes=[fptr,np.ctypeslib.ndpointer(dtype=np.float64,flags='C_CONTIGUOUS'),fptr,C.c_size_t]
lib.matched.restype=None
def make_table(host,cascade):
    r=host*2;hi=host*4
    fc=np.unique(np.r_[np.geomspace(500,18000,96),1500.,10000.])
    damp=np.unique(np.r_[np.linspace(0.23,0.85,25),float(np.float32(1.4142)-np.float32(.68)*np.float32(1.34))]) if not cascade else np.array([float(np.float32(1.4142)),float(np.float32(1.4142))+1e-6])
    # include entire host band (half candidate Nyquist)
    w=(np.arange(256)+.5)*(np.pi/2)/256
    V=np.exp(-1j*w[:,None]*np.arange(9)[None,:])
    table=np.empty((len(fc),len(damp),11))
    for i,f in enumerate(fc):
     for j,d in enumerate(damp):
      b4,a4,ps=svf(hi,f,d);ref=response(b4,a4,w/2)
      a=np.poly(ps**2).real
      den=np.polynomial.polynomial.polyval(np.exp(-1j*w),a)
      weight=1/np.maximum(abs(ref),1e-3)
      M=V*(weight/np.maximum(abs(den),1e-8))[:,None]
      target=ref*den*np.exp(-1j*w*4)*(weight/np.maximum(abs(den),1e-8))
      b=np.linalg.lstsq(np.vstack([M.real,M.imag,np.eye(9)*1e-6]),np.r_[target.real,target.imag,np.zeros(9)],rcond=1e-12)[0]
      table[i,j]=np.r_[b,a[1:]]
    return RegularGridInterpolator((np.log2(fc),damp),table,bounds_error=True)
def coeff(t,c,r,cascade,delay):
    # Explicit control delay so this stage's coefficient matches the time
    # of the intended output. Control histories before the first sample held.
    j=np.maximum(0,np.arange(len(c))-delay)
    d=np.full(len(c),float(np.float32(1.4142))) if cascade else (np.float32(1.4142)-r[j]*np.float32(1.34)).astype(np.float64)
    return np.ascontiguousarray(t(np.stack([np.log2(c[j].astype(np.float64)),d],axis=1)),dtype=np.float64)
def apply(x,c):
    y=np.empty_like(x);lib.matched(x,c,y,len(x));return y
rows=[]
for host in (48000,96000):
 t,t2=make_table(host,False),make_table(host,True)
 print(host,'table ready',flush=True)
 for moving in (False,True):
  for cut in (1500,10000):
   c,r,e=controls(host*2,moving,cut);c=np.pad(c,(0,8),mode='edge');r=np.pad(r,(0,8),mode='edge')
   co=coeff(t,c,r,False,4);c2=coeff(t2,c,r,True,8)
   # Verify each interpolated denominator is Schur stable (stationary only).
   for a in (co,c2):
    assert np.all(abs(a[:,10])<1) and np.all(1+a[:,9]+a[:,10]>0) and np.all(1-a[:,9]+a[:,10]>0)
   for f in (443,1759):
    for shape in ('plain','warp','fm'):
     src=source(host*4,f,moving,shape);x=np.pad(dec(src,2),((0,8),(0,0)))
     y1=apply(x,co);y2=apply(y1,c2)
     for mode,y,delay in ((1,y1,4),(4,y2,8)):
      refhi,_=filt(src,host,4,moving,cut,mode);ref=dec(refhi,4)
      standard_hi,_=filt(dec(src,2),host,2,moving,cut,mode);standard=dec(standard_hi,2)
      out=dec(f32(y[delay:delay+2*host]*e[:,None]),2)
      a=ref[host//8:7*host//8];b=out[host//8:7*host//8];s=standard[host//8:7*host//8]
      row=dict(host=host,pitch=f,source=shape,moving=int(moving),cutoff=cut,mode=mode,
       delay_candidate_samples=delay,finite=bool(np.isfinite(out).all()),
       standard_relative_db=db(rms(a-s)/max(rms(a),1e-20)),matched_relative_db=db(rms(a-b)/max(rms(a),1e-20)),
       standard_rms_change_db=db(rms(s)/rms(a)),matched_rms_change_db=db(rms(b)/rms(a)),
       ref_max_step=float(np.max(np.abs(np.diff(ref,axis=0)))),matched_max_step=float(np.max(np.abs(np.diff(out,axis=0)))),
       onset_relative_db=db(rms(ref[:host//20]-out[:host//20])/max(rms(ref[:host//20]),1e-20)),
       tail_relative_db=db(rms(ref[-host//20:]-out[-host//20:])/max(rms(ref[-host//20:]),1e-20)))
      rows.append(row)
   print(host,moving,cut,'complete',flush=True)
with (p/'dynamic-matched.csv').open('w',newline='') as f:
 w=csv.DictWriter(f,list(rows[0]));w.writeheader();w.writerows(rows)
print('rows',len(rows))
