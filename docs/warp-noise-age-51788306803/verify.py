# Offline independent verification of incomplete 48 kHz U artifact.
import csv,hashlib,pathlib,numpy as np,wave,gzip,shutil,re
root=pathlib.Path(__file__).parent
p=root/'evidence/full/native-edge-quality/warp-noise-age'
dest=root/'next/commit/docs/warp-noise-age-51788306803'
cases=(46,44,51,52,53,54,55,56,57,58)
def rd(f):return list(csv.DictReader(open(f)))
def save(n,rows):
 with open(dest/n,'w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def pcm(path):
 with wave.open(str(path),'rb') as f:
  assert (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())==(48000,2,3,288000)
  pcm=f.readframes(f.getnframes())
 q=np.frombuffer(pcm,dtype=np.uint8).reshape(-1,3).astype(np.int32);x=q[:,0]|q[:,1]<<8|q[:,2]<<16
 return ((x^0x800000)-0x800000).reshape(-1,2)/8388608.,hashlib.sha256(pcm).hexdigest()
def trace(label,sc):
 file,=(p/f'48000-{label}').glob(f'callback-trace-48000-128-16-8-{sc}-0-*.csv')
 r=rd(file);assert [int(x['index'])for x in r]==list(range(2250))
 return r
def db(x):return 10*np.log10(max(x,1e-30))
def stats(g):
 x=np.array([float(t['milliseconds']) for t in g]);c=np.array([int(t['thread_cycles']) for t in g])
 return dict(n=len(x),mean_ms=x.mean(),p50_ms=np.percentile(x,50),p95_ms=np.percentile(x,95),p99_ms=np.percentile(x,99),p999_ms=np.percentile(x,99.9),max_ms=x.max(),p999_slack_ms=1000/375-np.percentile(x,99.9),worst_slack_ms=1000/375-x.max(),misses=sum(x>1000/375),median_raw_cycles=np.median(c))
def full(t):return [r for r in t if (r['active'],r['released'],r['midi_events'])==('24','16','0')]
def check(ref,actual):
 for k,v in actual.items():assert abs(float(ref[k])-v)<1e-9,(k,v,ref[k])
priorpath=root.parent/'work-fortieth/next/commit/docs/warp-tail-age-51766464807'
prior={(int(r['scenario']),r['mode']):r['pcm_sha256'] for r in rd(priorpath/'metrics.csv') if r['rate']=='48000' and r['label'] in ('reference-B','pass0-N')}
qpath=root.parent/'work-fortysecond/next/commit/docs/warp-pending-drain-51780506591'
qhash={int(r['scenario']):r['pcm_sha256'] for r in rd(qpath/'metrics.csv') if r['rate']=='48000' and r['label']=='pass1-Q'}
m=rd(p/'metrics.csv');raw=0;waves={};hashes={}
groups={(int(r['scenario']),r['label'],r['group']):r for r in rd(p/'trace-groups.csv')}
pooled={(int(r['scenario']),r['mode'],r['group']):r for r in rd(p/'pooled.csv')}
for r in m:
 assert r['rate']=='48000'
 sc=int(r['scenario']);label=r['label'];x,h=pcm(p/f'48000-{label}'/f'render-0-8-{sc}.wav');assert h==r['pcm_sha256'];waves[label,sc]=x;hashes[label,sc]=h
 if r['mode'] in 'BN':assert h==prior[sc,r['mode']]
 elif sc in qhash:assert h==qhash[sc]
 t=trace(label,sc);raw+=len(t)
 for key,g in [('all',t),('full_no_midi',full(t))]:check(groups[sc,label,key],stats(g))
assert len(m)==50 and raw==112500 and len(groups)==100
for sc in cases:
 for mode,(a,b) in [('N',('pass0-N','pass3-N')),('U',('pass1-U','pass2-U'))]:
  assert hashes[a,sc]==hashes[b,sc]
  t=trace(a,sc)+trace(b,sc)
  for key,g in [('all',t),('full_no_midi',full(t))]:check(pooled[sc,mode,key],stats(g))
for r in rd(p/'parity.csv'):assert r['exact']=='True' and r['first']==r['second'] and (not r['expected'] or r['expected']==r['first'])
for label in ['pass0-N','pass1-U','pass2-U','pass3-N','reference-B','count-N','count-U']:
 for r in rd(p/f'48000-{label}/callbacks.csv'):
  sc=int(r['scenario'])
  for k,v in dict(rate=48000,block=128,voices=16,notes=8,wave=0,callbacks=2250,peak_active=24,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[k])==v
  assert (int(r['final_active']),int(r['final_released']))==((0,0) if sc>=56 else (24,16))
# count CSV stopped at failed U predicate; inspect raw native logs for BOTH arms.
oldroutes={(int(r['scenario']),int(r['oscillator'])):r for r in rd(priorpath/'coverage.csv') if r['rate']=='48000' and r['mode']=='N'}
rk=('full16_calls','starts','steals','retirements','startup_samples','phase_checks','wraps','splits','backwards')
route=[];noise=[];pending=[];drain=[];ages=[];filters=[];pf={}
def records(log,name):
 return [s.split(',')[1:] for s in log.splitlines() if s.startswith(name+',')]
for mode in 'NU':
 log=(p/f'48000-count-{mode}/native-run.log').read_text()
 before=len(route)
 for s in records(log,'QA_AGGREGATE_COUNTS'):
  sc,o,*v=map(int,s);assert tuple(v)==tuple(int(oldroutes[sc,o][k]) for k in rk)
  route.append(dict(rate=48000,mode=mode,scenario=sc,oscillator=o,**dict(zip(rk,v))))
 assert len(route)-before==20
 ds={}
 for s in records(log,'QA_DRAIN_COUNTS'):
  sc,st,frames,packets,resets,tail=map(int,s)
  if mode=='N':assert not any([st,frames,packets,resets,tail])
  else:assert [st,frames,packets,resets,tail]==([368,11776,23552,368,26496] if sc<56 else [176,5632,11264,176,12672])
  ds[sc]=frames;drain.append(dict(rate=48000,mode=mode,scenario=sc,steals=st,frames=frames,packets=packets,resets=resets,tail_frames=tail))
 assert set(ds)==set(cases)
 for s in records(log,'QA_TAIL_COUNTS'):assert not any(map(int,s[1:]))
 for s in records(log,'QA_PENDING_SOURCE'):
  sc=int(s[0]);counts=tuple(map(int,s[1:5]));energies=tuple(map(float,s[5:]))
  if mode=='N':pf[sc]=(counts,energies)
  else:assert pf[sc]==(counts,energies) and counts[0]==counts[1]==ds[sc]
  pending.append(dict(rate=48000,mode=mode,scenario=sc,**{f'count{i}':v for i,v in enumerate(counts)},**{f'energy{i}':v for i,v in enumerate(energies)}))
 for s in records(log,'QA_NOISE_AGE_COUNTS'):
  sc,v,g,e,o,d=map(int,s)
  if mode=='N':assert not any([v,g,e,o,d])
  else:
   assert v==int(oldroutes[sc,0]['full16_calls']) and d==ds[sc]
   if sc in (51,52,53):assert (g,e,o,d)==(6769272,6768504,11776,11776)
   else:assert g==e==o==0
  noise.append(dict(rate=48000,mode=mode,scenario=sc,visits=v,generated=g,emitted=e,old=o,draining=d))
 for s in records(log,'QA_AGE_GAIN_COUNTS'):
  sc,v,st,su,va,dr=map(int,s);assert v==su+va and dr<=va
  assert (v,st,su)==tuple(int(oldroutes[sc,0][k]) for k in ('full16_calls','starts','startup_samples'))
  ages.append(dict(rate=48000,mode=mode,scenario=sc,visits=v,starts=st,startup=su,valid=va,delayed_nonzero_drive=dr))
 for s in records(log,'QA_AGE_ONSET_FILTER_COUNTS'):
  sc,v,st,su,va,fc,res,fade=map(int,s);assert v==su+va and 0<fade<=va and 0<=fc<=va and 0<=res<=va
  if sc==58:assert fc>0
  filters.append(dict(rate=48000,mode=mode,scenario=sc,visits=v,starts=st,startup=su,valid=va,changed_fc=fc,changed_res=res,changed_fade=fade))
assert len(route)==40 and len(noise)==len(drain)==len(pending)==len(ages)==len(filters)==20
for name,rows in [('verified-route-coverage',route),('verified-noise-coverage',noise),('verified-drain-coverage',drain),('verified-pending-coverage',pending),('verified-age-coverage',ages),('verified-onset-filter-coverage',filters)]:save(name+'.csv',rows)
res=[]
for sc in cases:
 b=waves['reference-B',sc];off=109;n=len(b)-off-32;b=b[off:off+n]
 t=trace('pass0-N',sc);mask=np.zeros(n,bool);events=0
 for r in t:
  ev=int(r['midi_events']);i=int(r['index'])*128
  if not ev:continue
  for k in ([i,i+64] if ev==16 else [i]):
   events+=1;mask[max(0,k-96):min(n,k+240)]=True
 for mode,label in [('N','pass0-N'),('U','pass1-U')]:
  a=waves[label,sc][off+32:off+32+n];d=np.sum((a-b)**2,axis=1);ref=np.sum(b*b,axis=1)
  res.append(dict(rate=48000,scenario=sc,mode=mode,events=events,window_samples=int(mask.sum()),samples=n,window_fraction=float(mask.mean()),error_energy_fraction=float(d[mask].sum()/d.sum()),all_rel_error_db=db(d.sum()/ref.sum()),inside_rel_error_db=db(d[mask].sum()/ref[mask].sum()),outside_rel_error_db=db(d[~mask].sum()/ref[~mask].sum())))
save('event-residual-decomposition.csv',res)
for name in ['callbacks','trace-groups','pooled','metrics','parity','comparisons','windows','matched-cohorts']:
 shutil.copy2(p/(name+'.csv'),dest)
with open(p/'event-windows.csv','rb') as f,gzip.open(dest/'event-windows.csv.gz','wb',compresslevel=9) as g:shutil.copyfileobj(f,g)
for log in p.glob('*/native-run.log'):shutil.copy2(log,dest/(log.parent.name+'.log'))
print('Verified incomplete native run',len(m),'PCM',raw,'timed/reference callbacks',len(groups),'timing groups',len(route),'full route rows',len(noise),'noise rows',len(res),'residual partitions. 96k NOT executed.')
