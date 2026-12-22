"""Original dry source experiment; no JUCE/native/DAW claims.
Centres in both oscillators keep *exact* pitch and phase in every variant.
Preserve every tap and original weight normalization, spreadPower and 4x.
Test joint phase/pan/ratio geometry only. No EQ or saturation.
"""
import numpy as np, csv, pathlib,sys,itertools
from scipy.signal import resample_poly
from energy_balance import shape,geometry,legacy_gain
variants=('legacy','b-outer-aligned','b-alternate-phase','b-aligned-pair-pan','b-aligned-curved-ratio','b-alternate-curved-ratio')
def db(x):return 10*np.log10(max(float(x),1e-30))
def render(rate,n,detune,blend,width,notes,wave,rand,register,seconds,case):
 sr=rate*4;t=np.arange(round(sr*seconds),dtype=np.float64)/sr
 offsets={1:[0],4:[-9,-2,3,7],8:[-12,-5,0,3,7,10,15,19]}[notes]
 midi=[register+i for i in offsets];out=np.zeros((len(variants),len(t),2),np.float64)
 rng=np.random.default_rng(441)
 centre=1 if n%2 or n==2 else 2;outer=n-centre;share=1 if n==1 else 1-.46*blend
 for note in midi:
  f=440*2**((note-69)/12)
  for osc in (0,1):
   geom=geometry(n,osc,detune,rng,rand)
   gain=1 if n==1 else legacy_gain(share,centre,outer,sum(g[3]**2 for g in geom if not g[0]),width)
   for index,(central,ratio,phase,pan,_) in enumerate(geom):
    weight=(share/centre if central else (1-share)/max(1,outer))*gain*.5
    ring=int(round(abs(1-min(index,n-1-index)/max(1,(n-centre)/2))*max(1,(n-centre)/2)))
    cache={}
    for k,name in enumerate(variants):
     r,p,side=ratio,phase,pan
     if not central and osc==1:
      if name in ('b-outer-aligned','b-aligned-pair-pan','b-aligned-curved-ratio') or (name in ('b-alternate-phase','b-alternate-curved-ratio') and ring%2):
       # Same original phase law, change B orientation for selected pairs.
       p=-p
      if name=='b-aligned-pair-pan' and ring%2:side=-side
      if name in ('b-aligned-curved-ratio','b-alternate-curved-ratio') and detune>0:
       extent=36*detune*(.28+.72*detune)
       x=1200*np.log2(ratio)/extent
       r=2**(extent*(.65*x+.35*x**3)/1200)
     # All centre taps unchanged. Same original weight and sum order, no tap
     # removed; symmetric corner pan flips preserve spread power.
     key=(r,p)
     if key not in cache:
      step=f*r/sr;cache[key]=shape((t*(f*r)+step+p)%1,step,wave)
     sample=cache[key]*weight
     out[k,:,0]+=sample*(1+side*width);out[k,:,1]+=sample*(1-side*width)
 results=[]
 for k,name in enumerate(variants):
  x=resample_poly(out[k],1,4,axis=0);onset=x[:int(rate*.1)];v=x[int(rate*.2):]
  m=v.mean(axis=1);s=(v[:,0]-v[:,1])*.5;w=np.hanning(len(v));freq=np.fft.rfftfreq(len(v),1/rate)
  pm=np.abs(np.fft.rfft(m*w))**2;ps=np.abs(np.fft.rfft(s*w))**2
  total=(pm+ps)[freq>=20].sum()
  def band(lo,hi):
   mask=(freq>=lo)&(freq<hi)
   return db(pm[mask].sum()/total),db(ps[mask].sum()/total),db((pm+ps)[mask].sum()/total)
  lo,bside,body=band(120,500);bass,bs,bass_st=band(35,120);_,_,high=band(2000,8000)
  stpow=np.mean(v*v);mpow=np.mean(m*m);sidepow=np.mean(s*s)
  one=dict(case=case,rate=rate,taps=n,detune=detune,blend=blend,width=width,notes=notes,wave=wave,random=rand,register=register,seconds=seconds,variant=name,
      rms=float(np.sqrt(stpow)),mono_loss=db(mpow/stpow),corr=float((mpow-sidepow)/(mpow+sidepow)),crest_db=db(np.max(v*v)/stpow),
      onset_peak=float(np.max(np.abs(onset))),body_mid=lo,body_side=bside,body_total=body,bass_mid=bass,bass_total=bass_st,high_total=high)
  for h in range(1,13):
   f0=440*2**((register-69)/12)*h;mask=np.abs(freq-f0)<=max(3,.024*f0)
   one['h'+str(h)]=db(pm[mask].sum()/total) if notes==1 else float('nan')
  results.append(one)
 a=results[0]
 for r in results:
  r['match_db']=20*np.log10(a['rms']/r['rms'])
  r['matched_onset_peak_delta']=20*np.log10(r['onset_peak']/a['onset_peak'])+r['match_db']
  for key in ('mono_loss','corr','crest_db','body_mid','body_side','body_total','bass_mid','bass_total','high_total')+tuple('h'+str(h) for h in range(1,13)):
   r[key+'_delta']=r[key]-a[key]
 return results
def main():
 matrix=[]
 for register in (36,57,72):
  for d in (.25,.75,1):
   matrix.append((48000,16,d,.75,.9,1,'saw',0,register,1.5))
 for rate in (44100,48000,96000):
  for d in (.25,.75,1):
   matrix.append((rate,16,d,.75,.9,8,'saw',0,57,1.5))
 for register in (45,57,69):
  for d in (0,.75,1):
   matrix.append((48000,16,d,.75,.9,4,'pulse',.5,register,1.5))
 for n in (7,8,16):
  for d in (0,.75):
   matrix.append((48000,n,d,.75,.9,1,'saw',.5,57,1.5))
 for register in (36,57):
  for notes in (1,8):
   matrix.append((48000,16,.75,.75,.9,notes,'saw',0,register,4.))
 for d in (.75,1):
  matrix.append((48000,16,d,.75,0.,4,'saw',0,57,1.5))
 with open('geometry-study.csv','w',newline='') as f:
  writer=None
  for i,case in enumerate(matrix):
   rows=render(*case,i)
   if writer is None:writer=csv.DictWriter(f,fieldnames=rows[0].keys());writer.writeheader()
   writer.writerows(rows);f.flush();print(i,case,flush=True)
if __name__=='__main__':main()
