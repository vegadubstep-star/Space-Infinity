"""Independent 24-bit WAV residual analysis; no per-fixture time/gain-fit qualification."""
import csv, io, math, sys, wave, zipfile, hashlib
import numpy as np
from scipy.signal import correlate, correlation_lags
from pathlib import Path
p=Path(sys.argv[1]); out=Path(sys.argv[2])
root='native-edge-quality/'
def pcm(z,n):
 with wave.open(io.BytesIO(z.read(n))) as w:
  assert w.getnchannels()==2 and w.getsampwidth()==3 and w.getcomptype()=='NONE'
  rate=w.getframerate(); frames=w.getnframes(); payload=w.readframes(frames)
  assert len(payload)==frames*6
 b=np.frombuffer(payload,np.uint8).reshape(-1,3).astype(np.int32)
 a=(b[:,0]|(b[:,1]<<8)|(b[:,2]<<16)); a=(a ^ (1<<23))-(1<<23)
 return rate, a.reshape(-1,2).astype(np.float64)/(1<<23), hashlib.sha256(payload).hexdigest()
def db(a,b): return 10*math.log10(max(a,1e-30)/max(b,1e-30))
def evaluate(a,b):
 e=b-a
 return db(np.mean(e*e),np.mean(a*a)),float(np.max(abs(e))),db(np.mean(b*b),np.mean(a*a))
with zipfile.ZipFile(p) as z:
 names=sorted(n[len(root+'pass0-4x/'):] for n in z.namelist() if n.startswith(root+'pass0-4x/') and n.endswith('.wav'))
 assert len(names)==144
 factors=['4x','1x','1x-hq-prev','1x-hq','1x-hq-mip-prev','1x-hq-mip-four','1x-hq-mip','1x-hq-triangle','1x-hq-triangle-vector','1x-hq-compact-mixed','1x-hq-note-shared','1x-hq-attack-shared']
 rows=[]
 for name in names:
  rate,a,refsha=pcm(z,root+'pass0-4x/'+name)
  for i,f in enumerate(factors):
   r,b,sha=pcm(z,root+f'pass{i}-{f}/'+name)
   assert r==rate and b.shape==a.shape
   direct,peak,lev=evaluate(a,b)
   # Diagnostic only: lag bounded +/- 128 samples, full rendered waveform;
   # no gain normalization or arbitrary phase rotation. Never use this fit as a passing gate.
   if name.startswith('render-'):
    search=correlate(np.sum(b,axis=1),np.sum(a,axis=1),mode='full',method='fft')
    lags=correlation_lags(len(b),len(a),mode='full')
    mask=(lags>=-128)&(lags<=128)
    lag=int(lags[mask][np.argmax(search[mask])])
    aa=a[max(0,-lag):len(a)-max(0,lag)];bb=b[max(0,lag):len(b)-max(0,-lag)]
    aligned,apeak,_=evaluate(aa,bb)
   else: lag=0;aligned=direct;apeak=peak
   rows.append(dict(file=name,factor=f,rate=rate,frames=len(a),sha256_pcm=sha,reference_sha256_pcm=refsha,direct_residual_db=direct,peak_abs=peak,rms_delta_db=lev,diagnostic_integer_lag=lag,lag_aligned_residual_db=aligned,lag_aligned_peak_abs=apeak))
 assert len(rows)==1728
 with out.open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
 for f in ('1x','1x-hq-mip','1x-hq-compact-mixed','1x-hq-attack-shared'):
  r=[x for x in rows if x['factor']==f and x['file'].startswith('render-')]
  print(f,'24 multivoice/single control renders, lag min,max',min(x['diagnostic_integer_lag'] for x in r),max(x['diagnostic_integer_lag'] for x in r),'direct worst',max(x['direct_residual_db'] for x in r),'lag-aligned worst/median/best',max(x['lag_aligned_residual_db'] for x in r),np.median([x['lag_aligned_residual_db'] for x in r]),min(x['lag_aligned_residual_db'] for x in r))
