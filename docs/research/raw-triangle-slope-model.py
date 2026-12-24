# Source-only numerical experiment: same raw step sinc kernel integral for a
# continuous analytic triangle, not plug-in audio and not a release test.
import numpy as np, csv, pathlib
radius=16; resolution=256; fc=.42
t=np.arange(radius*resolution+1)/resolution
h=2*fc*np.sinc(2*fc*t)*(.42+.5*np.cos(np.pi*t/radius)+.08*np.cos(2*np.pi*t/radius))
def reverse_integral(v):
 return np.r_[np.cumsum(((v[:-1]+v[1:])*.5/resolution)[::-1])[::-1],0.]
area=reverse_integral(h); tail=-area/(2*area[0]);tail[0]=-.5;tail[-1]=0
ramp=reverse_integral(-tail)
rows=[]
for rate in (44100,48000,96000):
 for hz in (110,220,440,880,1760,3520):
  step=hz/rate;phase=(np.arange(rate)*step)%1
  raw=4*abs(phase-.5)-1
  ext=radius*step
  # exact periodic slope jumps; both sides and all overlapping periods.
  def correction(p):
   p=p%1; acc=np.zeros_like(p)
   for k in range(int(np.ceil(ext))+1):
    for dist in (p+k,1-p+k):
     acc+=np.interp(dist/step,t,ramp,right=0)
   return acc
  new=raw+8*step*(correction(phase-.5)-correction(phase))
  ideal=np.zeros_like(phase)
  for n in range(1,int(.5/step)+1,2):
   ideal+=8/np.pi**2/n**2*np.cos(2*np.pi*n*phase)
  rawfft=abs(np.fft.rfft(raw));newfft=abs(np.fft.rfft(new));ref=abs(np.fft.rfft(ideal))
  mask=ref>ref[hz]*1e-9
  def db(x):return 20*np.log10(max(x,1e-15))
  lo=(np.arange(len(ref))>0)&(np.arange(len(ref))<.8*hz)
  rows.append(dict(rate=rate,hz=hz,legacy_subfundamental_dbc=db(np.linalg.norm(rawfft[lo])/rawfft[hz]),candidate_subfundamental_dbc=db(np.linalg.norm(newfft[lo])/newfft[hz]),raw_nonharmonic_dbc=db(np.linalg.norm(rawfft[~mask])/rawfft[hz]),candidate_nonharmonic_dbc=db(np.linalg.norm(newfft[~mask])/newfft[hz]),candidate_fundamental_error_db=db(newfft[hz]/ref[hz]),candidate_1_to_11_max_error_db=max(abs(db(newfft[n*hz]/ref[n*hz])) for n in range(1,12,2) if n*hz<.32*rate)))
p=pathlib.Path(__file__).with_suffix('.csv')
with p.open('w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
print(*[row for row in rows if row['rate']==48000],sep='\n')
