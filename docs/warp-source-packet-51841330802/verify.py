"""Independent verifier for exact raw X count artifact. Run from workspace base."""
from trajectory import P,load
from collections import Counter
import pandas as pd,numpy as np
import pathlib, re, json
prior=pathlib.Path('work-fortyninth/next/commit/docs/warp-lfo-51831784000')
q=pd.read_csv(P/'source-packet-qualification.csv')
windows=pd.read_csv(P/'capture-windows.csv')
callbacks=pd.read_csv(P/'callbacks.csv')
assert len(q)==4576 and len(windows)==88 and len(callbacks)==22
assert callbacks.callbacks.sum()==49500
assert (callbacks[['new_calls','new_bytes','delete_calls']]==0).all().all()
assert (callbacks.peak_active==24).all() and (callbacks.voices==16).all()
assert (callbacks[callbacks.scenario<56].peak_released==16).all()
names=['QA_AGGREGATE_COUNTS','QA_AGE_GAIN_COUNTS','QA_AGE_ONSET_FILTER_COUNTS','QA_TAIL_COUNTS','QA_PENDING_SOURCE','QA_DRAIN_COUNTS','QA_NOISE_AGE_COUNTS','QA_FINE_LOCAL_COUNTS','QA_AMP_LOCAL_COUNTS','QA_AMP_DEMAND_COUNTS','QA_DRIVE_LOCAL_COUNTS','QA_AGE_PACKET_COUNTS','QA_LFO_COHORT_COUNTS','QA_PITCH_COUNTS']
natives=0;records=0;packets=0;events=[0,0,0];full=0;frames=0
for d in sorted(P.glob('*-count-X')):
 old=(prior/(d.name+'.log')).read_text().splitlines()
 new=(d/'native-run.log').read_text().splitlines()
 counts=lambda x:Counter(line.strip() for line in x if line.split(',')[0] in names)
 assert counts(old)==counts(new),d
 natives+=sum(counts(new).values())
 rate,suite,*_=d.name.split('-');rate=int(rate);block=rate//375
 for t in d.glob('callback-trace-*.csv'):
  tr=pd.read_csv(t);assert len(tr)==2250 and np.array_equal(tr['index'],np.arange(2250))
  full+=len(tr[(tr.active==24)&(tr.released==16)&(tr.midi_events==0)])
 for p in sorted(d.glob('source-packets-*.gz')):
  n,geo,a=load(p);assert n==block and len(a)==4*block*48
  records+=len(a);sc=int(p.name.split('-')[-1].split('.')[0])
  assert np.isfinite(geo).all() and (geo[:,0,:]>0).all()
  st=(a['rate'][:,None]*a['ratios'])*(1+a['detune'][:,None]*a['spreads']);end=a['before']+st
  wrap=end>=1;assert np.array_equal(end-wrap,a['after'])
  split=np.where(a['osc']==0,.5,.5+.45*a['amount'].astype('f8'));prev=np.where(a['osc']==0,.5,.5+.45*a['previous'].astype('f8'))
  assert np.all(st-(split-prev)[:,None]>1e-12)
  d0=a['before']-prev[:,None];d1=end-split[:,None]
  fwd=(d0<0)&(d1>=0);fwd1=(d0<1)&(d1>=1);back=(d0>0)&(d1<=0)
  events[0]+=int(wrap.sum());events[1]+=int(fwd.sum()+fwd1.sum()+back.sum());events[2]+=int(back.sum())
  zz=q[(q.suite==suite)&(q.host==rate)&(q.scenario==sc)]
  ww=windows[(windows.suite==suite)&(windows.host==rate)&(windows.scenario==sc)]
  for w in range(4):
   z=a[a['window']==w];assert len(z)==block*48
   assert np.all((z['frame']-1)//block==[200,230,700,1000][w])
   sel=ww[ww.window==w];assert len(sel)==1 and int(sel.record_count.iloc[0])==len(z)
   keys={}
   for i,r in enumerate(z):keys.setdefault((int(r['slot']),int(r['osc']),int(r['age'])),[]).append(i)
   for (slot,osc,age),ix in keys.items():
    x=z[ix];s=zz[(zz.window==w)&(zz.slot==slot)&(zz.osc==osc)&(zz.age==age)]
    assert len(s)==1;s=s.iloc[0]
    assert len(x)==s.records and int(s.full_packet)==int(len(x)==block)
    assert np.all(np.diff(x['frame'])==1) and np.all(np.diff(x['sourceN'])==1)
    assert np.array_equal(x['before'][1:],x['after'][:-1])
    assert np.array_equal(x['previous'][1:],x['amount'][:-1])
    for k in ('rate','detune','amount','ratios','spreads'):
     assert int(s['constant_'+k])==int(np.all(x[k]==x[k][0]))
    assert s.sourceN_first==x['sourceN'][0] and s.sourceN_last==x['sourceN'][-1]
    packets+=1
   for o in (0,1):
    y=z[z['osc']==o];y=y[np.lexsort((y['slot'],y['frame']))].reshape(block,24)
    assert np.all(y['ratios']==y['ratios'][:,:1,:]) and np.all(y['spreads']==y['spreads'][:,:1,:])
    assert np.all(np.diff(y['ratios'][:,0],n=2,axis=0)==0)
    frames+=block
assert packets==len(q) and records==q.records.sum()
print(json.dumps(dict(native_count_rows=natives,actual_records=records,actual_phase_advances=records*16,packet_rows=packets,exact_shared_ratio_frame_osc_groups=frames,full_no_midi_count_callbacks=full,wrap_events=events[0],split_events=events[1],backward_events=events[2],zero_allocation_callbacks=int(callbacks.callbacks.sum())),indent=2))
