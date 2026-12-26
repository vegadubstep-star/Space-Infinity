import numpy as np, pandas as pd
from pathlib import Path
from scipy.signal import resample_poly
root=Path(__file__).parent
def db(x):return 20*np.log10(max(float(x),1e-150))
def rms(x):return np.sqrt(np.mean(x*x))
d=pd.read_csv(root/'broad-times.csv',header=None,names=['case','pass','route','ms','calls'])
rows=[]
for name,g in d.groupby('case',sort=False):
 if len(g)!=6: continue
 a,b=[np.fromfile(root/'broad-output'/f'{name}-{i}.f32',dtype='<f4').reshape(-1,2).astype(float) for i in (0,1)]
 # exactly same source age. Actual plugin decimator not modeled.
 aa,bb=[resample_poly(x,1,4,axis=0,window=('kaiser',12)) for x in (a,b)]
 def corr(x):return np.corrcoef(x[:,0],x[:,1])[0,1]
 ar=g[g.route==0];br=g[g.route==1]
 rows.append(dict(case=name,raw_rel_db=db(rms(b-a)/rms(a)),common_rel_db=db(rms(bb-aa)/rms(aa)),max_abs_raw=np.max(np.abs(b-a)),max_abs_common=np.max(np.abs(bb-aa)),rms_delta_db=db(rms(bb)/rms(aa)),mono_delta_db=db(rms(bb.mean(axis=1))/rms(aa.mean(axis=1))),corr_delta=corr(bb)-corr(aa),max_step_delta=np.max(np.abs(np.diff(bb,axis=0)))-np.max(np.abs(np.diff(aa,axis=0))),ref_ms=ar.ms.median(),candidate_ms=br.ms.median(),saving_pct=100*(1-br.ms.median()/ar.ms.median()),reference_calls=ar.calls.iloc[0],candidate_calls=br.calls.iloc[0]))
p=pd.DataFrame(rows);p.to_csv(root/'broad-metrics.csv',index=False); print(p.round(7).to_string(index=False))
