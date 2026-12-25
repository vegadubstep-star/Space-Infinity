import csv,hashlib,pathlib,numpy as np,wave,gzip,shutil
root=pathlib.Path(__file__).parent;p=root/'evidence/full/native-edge-quality/warp-noise-age';dest=root/'next/commit/docs/warp-noise-age-51795384814';dest.mkdir(parents=True,exist_ok=True)
cases=(46,44,51,52,53,54,55,56,57,58);labels=('pass0-N','pass1-U','pass2-U','pass3-N','reference-B')
def rd(f):return list(csv.DictReader(open(f)))
def save(n,rows):
 with open(dest/n,'w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def pcm(path,host):
 with wave.open(str(path),'rb') as f:
  assert (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())==(host,2,3,6*host)
  pcm=f.readframes(f.getnframes())
 q=np.frombuffer(pcm,dtype=np.uint8).reshape(-1,3).astype(np.int32);x=q[:,0]|q[:,1]<<8|q[:,2]<<16
 return ((x^0x800000)-0x800000).reshape(-1,2)/8388608.,hashlib.sha256(pcm).hexdigest()
def trace(host,label,sc):
 file,=(p/f'{host}-{label}').glob(f'callback-trace-{host}-{host//375}-16-8-{sc}-0-*.csv')
 r=rd(file);assert [int(x['index'])for x in r]==list(range(2250))
 return r
def db(x):return 10*np.log10(max(x,1e-30))
def stats(g):
 x=np.array([float(t['milliseconds']) for t in g]);c=np.array([int(t['thread_cycles']) for t in g])
 return dict(n=len(x),mean_ms=x.mean(),p50_ms=np.percentile(x,50),p95_ms=np.percentile(x,95),p99_ms=np.percentile(x,99),p999_ms=np.percentile(x,99.9),max_ms=x.max(),p999_slack_ms=1000/375-np.percentile(x,99.9),worst_slack_ms=1000/375-x.max(),misses=sum(x>1000/375),median_raw_cycles=np.median(c))
def full(t):return [r for r in t if (r['active'],r['released'],r['midi_events'])==('24','16','0')]
def check(ref,actual):
 for k,v in actual.items():assert abs(float(ref[k])-v)<1e-9,(k,v,ref[k])
old=root.parent/'work-fortieth/next/commit/docs/warp-tail-age-51766464807'
qpath=root.parent/'work-fortysecond/next/commit/docs/warp-pending-drain-51780506591'
upart=root.parent/'work-fortythird/next/commit/docs/warp-noise-age-51788306803'
prior={(int(r['rate']),int(r['scenario']),r['mode']):r['pcm_sha256'] for r in rd(old/'metrics.csv') if r['label'] in ('reference-B','pass0-N')}
qhash={(int(r['rate']),int(r['scenario'])):r['pcm_sha256'] for r in rd(qpath/'metrics.csv') if r['label']=='pass1-Q'}
uhash={int(r['scenario']):r['pcm_sha256'] for r in rd(upart/'metrics.csv') if r['label']=='pass1-U'}
m=rd(p/'metrics.csv');groups={(int(r['rate']),int(r['scenario']),r['label'],r['group']):r for r in rd(p/'trace-groups.csv')};pooled={(int(r['rate']),int(r['scenario']),r['mode'],r['group']):r for r in rd(p/'pooled.csv')}
def records(log,name):return [s.split(',')[1:] for s in log.splitlines() if s.startswith(name+',')]
rk=('full16_calls','starts','steals','retirements','startup_samples','phase_checks','wraps','splits','backwards')
route=[];noise=[];pending=[];drain=[];ages=[];filters=[];res=[];fields=[];raw=0
for host in (48000,96000):
 waves={};hashes={};traces={};pf={};oldroutes={(int(r['scenario']),int(r['oscillator'])):r for r in rd(old/'coverage.csv') if int(r['rate'])==host and r['mode']=='N'}
 for r in m:
  if int(r['rate'])!=host:continue
  sc=int(r['scenario']);label=r['label'];x,h=pcm(p/f'{host}-{label}'/f'render-0-8-{sc}.wav',host);assert h==r['pcm_sha256'];waves[label,sc]=x;hashes[label,sc]=h
  if r['mode'] in 'BN':assert h==prior[host,sc,r['mode']]
  else:
   if (host,sc) in qhash:assert h==qhash[host,sc]
   if host==48000:assert h==uhash[sc]
  t=trace(host,label,sc);traces[label,sc]=t;raw+=len(t)
  for key,g in [('all',t),('full_no_midi',full(t))]:check(groups[host,sc,label,key],stats(g))
 for sc in cases:
  for mode,(a,b) in [('N',('pass0-N','pass3-N')),('U',('pass1-U','pass2-U'))]:
   assert hashes[a,sc]==hashes[b,sc];t=traces[a,sc]+traces[b,sc]
   for key,g in [('all',t),('full_no_midi',full(t))]:check(pooled[host,sc,mode,key],stats(g))
 for label in (*labels,'count-N','count-U'):
  cb=rd(p/f'{host}-{label}/callbacks.csv');assert {int(r['scenario']) for r in cb}==set(cases)
  for r in cb:
   sc=int(r['scenario'])
   for k,v in dict(rate=host,block=host//375,voices=16,notes=8,wave=0,callbacks=2250,peak_active=24,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[k])==v
   assert (int(r['final_active']),int(r['final_released']))==((0,0) if sc>=56 else (24,16))
 for mode in 'NU':
  log=(p/f'{host}-count-{mode}/native-run.log').read_text();ds={}
  for s in records(log,'QA_AGGREGATE_COUNTS'):
   sc,o,*v=map(int,s);assert tuple(v)==tuple(int(oldroutes[sc,o][k]) for k in rk)
   route.append(dict(rate=host,mode=mode,scenario=sc,oscillator=o,**dict(zip(rk,v))))
  for s in records(log,'QA_DRAIN_COUNTS'):
   sc,st,frames,packets,resets,tail=map(int,s)
   if mode=='N':assert not any([st,frames,packets,resets,tail])
   else:assert frames==32*st and packets==2*frames and resets==st and st>0 and tail>0
   ds[sc]=frames;drain.append(dict(rate=host,mode=mode,scenario=sc,steals=st,frames=frames,packets=packets,resets=resets,tail_frames=tail))
  assert set(ds)==set(cases)
  for s in records(log,'QA_TAIL_COUNTS'):assert not any(map(int,s[1:]))
  for s in records(log,'QA_PENDING_SOURCE'):
   sc=int(s[0]);counts=tuple(map(int,s[1:5]));energies=tuple(map(float,s[5:]));assert all(np.isfinite(e) and e>=0 for e in energies)
   if mode=='N':pf[sc]=(counts,energies)
   else:assert pf[sc]==(counts,energies) and counts[0]==counts[1]==ds[sc]
   pending.append(dict(rate=host,mode=mode,scenario=sc,**{f'count{i}':v for i,v in enumerate(counts)},**{f'energy{i}':v for i,v in enumerate(energies)}))
  for s in records(log,'QA_NOISE_AGE_COUNTS'):
   sc,v,g,e,o,d=map(int,s)
   if mode=='N':assert not any([v,g,e,o,d])
   else:
    assert v==int(oldroutes[sc,0]['full16_calls']) and d==ds[sc]
    if sc in (51,52,53):assert 0<e<=g<=v and g-e==768 and o==d
    else:assert g==e==o==0
   noise.append(dict(rate=host,mode=mode,scenario=sc,visits=v,generated=g,emitted=e,old=o,draining=d))
  for s in records(log,'QA_AGE_GAIN_COUNTS'):
   sc,v,st,su,va,dr=map(int,s);assert v==su+va and dr<=va
   assert (v,st,su)==tuple(int(oldroutes[sc,0][k]) for k in ('full16_calls','starts','startup_samples'))
   ages.append(dict(rate=host,mode=mode,scenario=sc,visits=v,starts=st,startup=su,valid=va,delayed_nonzero_drive=dr))
  for s in records(log,'QA_AGE_ONSET_FILTER_COUNTS'):
   sc,v,st,su,va,fc,r,fade=map(int,s);assert v==su+va and 0<fade<=va and 0<=fc<=va and 0<=r<=va
   if sc==58:assert fc>0
   filters.append(dict(rate=host,mode=mode,scenario=sc,visits=v,starts=st,startup=su,valid=va,changed_fc=fc,changed_res=r,changed_fade=fade))
  for name in ('QA_FINE_LOCAL_COUNTS','QA_AMP_LOCAL_COUNTS','QA_AMP_DEMAND_COUNTS','QA_DRIVE_LOCAL_COUNTS'):
   for s in records(log,name):fields.append(dict(rate=host,mode=mode,scenario=int(s[0]),category=name,counts=','.join(s[1:])))
 for sc in cases:
  b=waves['reference-B',sc];off=109 if host==48000 else 157;n=len(b)-off-32;b=b[off:off+n];mask=np.zeros(n,bool);events=0;block=host//375
  for r in traces['pass0-N',sc]:
   ev=int(r['midi_events']);i=int(r['index'])*block
   if not ev:continue
   for k in ([i,i+block//2] if ev==16 else [i]):
    events+=1;mask[max(0,k-int(.002*host)):min(n,k+int(.005*host))]=True
  for mode,label in [('N','pass0-N'),('U','pass1-U')]:
   a=waves[label,sc][off+32:off+32+n];d=np.sum((a-b)**2,axis=1);ref=np.sum(b*b,axis=1)
   res.append(dict(rate=host,scenario=sc,mode=mode,events=events,window_samples=int(mask.sum()),samples=n,window_fraction=float(mask.mean()),error_energy_fraction=float(d[mask].sum()/d.sum()),all_rel_error_db=db(d.sum()/ref.sum()),inside_rel_error_db=db(d[mask].sum()/ref[mask].sum()),outside_rel_error_db=db(d[~mask].sum()/ref[~mask].sum()),max_abs_difference=float(np.max(abs(a-b)))))
assert len(m)==100 and raw==225000 and len(groups)==200 and len(pooled)==80
assert len(route)==80 and len(noise)==len(drain)==len(pending)==len(ages)==len(filters)==len(res)==40 and len(fields)==160
for name,rows in [('coverage',route),('noise-coverage',noise),('drain-coverage',drain),('pending-coverage',pending),('age-coverage',ages),('onset-filter-coverage',filters)]:
 orig=rd(p/(name+'.csv'));key=lambda r:tuple(str(r[k]) for k in ('rate','mode','scenario')+ (('oscillator',) if name=='coverage' else ()))
 actual={key(r):r for r in rows};assert len(orig)==len(actual)
 for r in orig:check({k:v for k,v in r.items() if k!='mode'},{k:v for k,v in actual[key(r)].items() if k!='mode'})
 shutil.copy2(p/(name+'.csv'),dest)
save('event-residual-decomposition.csv',res);save('verified-note-field-counts.csv',fields)
for name in ['callbacks','trace-groups','pooled','metrics','parity','comparisons','windows','matched-cohorts','tail-coverage']:
 shutil.copy2(p/(name+'.csv'),dest)
for name in ('event-windows.csv','report.json'):
 with open(p/name,'rb') as f,gzip.open(dest/(name+'.gz'),'wb',compresslevel=9) as g:shutil.copyfileobj(f,g)
for log in p.glob('*/native-run.log'):shutil.copy2(log,dest/(log.parent.name+'.log'))
print('Verified',len(m),'PCM',raw,'callbacks',len(groups),'timing groups',len(route),'full route rows',len(noise),'noise rows',len(res),'residual partitions.')
