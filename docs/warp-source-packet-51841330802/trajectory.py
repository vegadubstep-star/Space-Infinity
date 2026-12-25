import numpy as np, pandas as pd, struct,gzip,pathlib
P=pathlib.Path('work-fiftieth/evidence/full/native-edge-quality/warp-source-packet-capture')
dtype=np.dtype([("frame","<u8"),("age","<u8"),("sourceN","<u8"),("slot","<u4"),("osc","<u4"),("mode","<u4"),("window","<u4"),("rate","<f8"),("detune","<f8"),("ratios","<f8",(16,)),("spreads","<f8",(16,)),("before","<f8",(16,)),("after","<f8",(16,)),("amount","<f4"),("previous","<f4"),("gain","<f4"),("width","<f4"),("mid","<f4"),("side","<f4")])
def load(path):
 with gzip.open(path,'rb') as f:
  magic,cnt,b,sz=struct.unpack('<8sQII',f.read(24));geo=np.frombuffer(f.read(256),'<f4').reshape(2,2,16);a=np.frombuffer(f.read(),dtype)
 assert magic==b'SIPK0001' and sz==592 and len(a)==cnt
 return b,geo,a
def inspect():
 rows=[]
 for p in sorted(P.glob('*/*.gz')):
  b,g,a=load(p);sc=int(p.name.split('-')[-1].split('.')[0]);suite=p.parent.name.split('-')[1];host=b*375
  # an independent binary repeat of actual native phase and all positive geometry
  step=(a['rate'][:,None]*a['ratios'])*(1+a['detune'][:,None]*a['spreads'])
  end=a['before']+step
  assert np.array_equal(end-(end>=1),a['after'])
  assert (step>0).all() and (step<.5).all()
  assert (g[:,0,:]>0).all()
  for w in (0,2,3): # whole overlap windows; MIDI/steal separately
   for o in (0,1):
    z=a[(a['window']==w)&(a['osc']==o)]
    # order by frame, slot
    z=z[np.lexsort((z['slot'],z['frame']))].reshape(b,24)
    assert np.all(z['frame']==z['frame'][:,:1])
    assert np.all(z['slot']==z['slot'][:1,:])
    assert np.all(z['ratios']==z['ratios'][:,:1,:])
    assert np.all(z['spreads']==z['spreads'][:,:1,:])
    rate=z['rate'];det=z['detune'];amount=z['amount']
    # group normalized rate trajectories ignoring 1e-12 relative perturbations
    norm=rate/rate[:1,:]
    cohorts=[];err=0
    for k in range(24):
     matches=[j for j in cohorts if np.max(abs(norm[:,k]-norm[:,j]))<=1e-12 and np.array_equal(det[:,k],det[:,j])]
     if matches:err=max(err,np.max(abs(norm[:,k]-norm[:,matches[0]])))
     else:cohorts.append(k)
    # shape groups (exact same prev/current warp)
    nr=len(np.unique(np.round(norm.T,12),axis=0))
    nd=len(np.unique(det.T,axis=0))
    na=len(np.unique(amount.T,axis=0))
    # actual ratio vector linear interpolation? check differences/curvature and spread
    rr=z['ratios'][:,0,:]; ss=z['spreads'][:,0,:]
    # ratio shape law from detune relative differences
    rows.append(dict(host=host,suite=suite,scenario=sc,window=w,osc=o,rate_trajectory_groups=nr,detune_groups=nd,amount_groups=na,rate_detune_cohorts=len(cohorts),cohort_max_error=err,
      rate_min=rate.min(),rate_max=rate.max(),ratio_span=float(np.max(np.ptp(rr,axis=0))),detune_span=float(np.max(np.ptp(det,axis=0))),
      ratio_diff2=float(np.max(abs(np.diff(rr,n=2,axis=0)))),spread_span=float(np.max(np.ptp(ss,axis=0)))))
 d=pd.DataFrame(rows);d.to_csv('work-fiftieth/local/trajectory-sharing.csv',index=False)
 print(d.groupby(['host','suite','scenario'])[['rate_trajectory_groups','detune_groups','amount_groups','rate_detune_cohorts','ratio_span','ratio_diff2']].agg(['min','max']).to_string())
if __name__=='__main__':inspect()
