import numpy as np,csv,itertools,pathlib
root=pathlib.Path(__file__).resolve().parent
rows=[]
def read(k,f,hz,fc,r,d,t):
 a=np.fromfile(root/'raw'/f'{k}-{f}-{hz}-{fc}-{r}-{d}-{t}.bin',dtype=np.float32).astype(float)
 assert len(a)==48000*f
 return a,np.fft.rfft(a)/len(a)
def db(p):return 10*np.log10(max(float(p),1e-30))
for hz,fc,r,d,t in itertools.product((881,1759,4999),(2500,10000),(20,85),(75,250),(0,1)):
 refx,ref=read(0,8,hz,fc,r,d,t)
 band=np.arange(20,20001)
 mask=np.ones(len(band),bool)
 if not t:mask=(band%hz)!=0
 for k,f in [(0,1),(0,2),(0,4),(0,8),(1,1),(2,1)]:
  x,y=read(k,f,hz,fc,r,d,t)
  refband=ref[band];yy=y[band]
  ratio=yy[hz-20]/refband[hz-20]
  m=dict(kind=k,factor=f,hz=hz,cutoff=fc,resonance=r/100,drive=d/100,two_tone=t,rms_dbfs=db(np.mean(x*x)),peak=max(abs(x)),
      common_complex_error_db=db(np.sum(abs(yy-refband)**2)/np.sum(abs(refband)**2)),
      common_level_delta_db=db(np.sum(abs(yy)**2)/np.sum(abs(refband)**2)),
      fundamental_level_delta_db=db(abs(ratio)**2),fundamental_phase_delta_rad=np.angle(ratio),
      nonharmonic_db=(db(np.sum(abs(yy[mask])**2)/np.sum(abs(yy)**2)) if not t else ''))
  rows.append(m)
with (root/'spectral.csv').open('w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
for k,f in [(0,1),(0,2),(0,4),(1,1),(2,1)]:
 a=[r for r in rows if r['kind']==k and r['factor']==f]
 print(k,f,'median/worst complex error',np.median([r['common_complex_error_db'] for r in a]),max(r['common_complex_error_db'] for r in a),
  'max level/fundamental/phase',max(abs(r['common_level_delta_db']) for r in a),max(abs(r['fundamental_level_delta_db']) for r in a),max(abs(r['fundamental_phase_delta_rad']) for r in a))
for k,f in [(0,1),(0,2),(0,4),(0,8),(1,1),(2,1)]:
 a=[r for r in rows if r['kind']==k and r['factor']==f and r['hz']==4999 and r['cutoff']==10000 and r['resonance']==.85 and r['drive']==2.5 and not r['two_tone']]
 print(a[0])
