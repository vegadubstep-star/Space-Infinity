import csv, hashlib, pathlib, numpy as np, wave, json, collections, gzip, shutil
root=pathlib.Path(__file__).parent
p=root/'evidence/full/native-edge-quality/warp-age-onset-filter'
dest=root/'next/commit/docs/warp-age-onset-filter-51758675617'
def rd(f):return list(csv.DictReader(open(f)))
def save(n,rows):
 with open(dest/n,'w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def pcm(path,rate):
 with wave.open(str(path),'rb') as f:
  assert (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())==(rate,2,3,rate*6)
  pcm=f.readframes(f.getnframes())
 q=np.frombuffer(pcm,dtype=np.uint8).reshape(-1,3).astype(np.int32)
 x=q[:,0]|q[:,1]<<8|q[:,2]<<16
 return ((x^0x800000)-0x800000).reshape(-1,2)/8388608.,hashlib.sha256(pcm).hexdigest()
def trace(rate,label,sc):
 file,=(p/f'{rate}-{label}').glob(f'callback-trace-{rate}-{rate//375}-16-8-{sc}-0-*.csv')
 r=rd(file);assert [int(x['index'])for x in r]==list(range(2250))
 return r
def db(x):return 10*np.log10(max(x,1e-30))
m=rd(p/'metrics.csv');res=[];raw=0;allhash={}
groups={(int(r['rate']),int(r['scenario']),r['label'],r['group']):r for r in rd(p/'trace-groups.csv')}
for r in m:
 rate=int(r['rate']);sc=int(r['scenario']);label=r['label']
 x,h=pcm(p/f'{rate}-{label}'/f'render-0-8-{sc}.wav',rate);assert h==r['pcm_sha256'];allhash[rate,sc,label]=h
 t=trace(rate,label,sc);raw+=len(t)
 for key,g in [('all',t),('full_no_midi',[x for x in t if (x['active'],x['released'],x['midi_events'])==('24','16','0')])]:
  ref=groups[rate,sc,label,key];v=np.array([float(x['milliseconds'])for x in g]);assert len(v)==int(ref['n'])
  for k,val in [('mean_ms',v.mean()),('p50_ms',np.percentile(v,50)),('p95_ms',np.percentile(v,95)),('p99_ms',np.percentile(v,99)),('p999_ms',np.percentile(v,99.9)),('max_ms',v.max()),('misses',sum(v>1000/375))]:
   assert abs(float(ref[k])-val)<1e-9,(rate,sc,label,k,val,ref[k])
assert len(m)==140 and raw==315000
for r in rd(p/'parity.csv'):
 assert r['exact']=='True' and r['first']==r['second'] and (not r['expected'] or r['expected']==r['first'])
for rate in [48000,96000]:
 for sc in [46,44,51,52,53,54,55,56,57,58]:
  block=rate//375
  b,_=pcm(p/f'{rate}-reference-B'/f'render-0-8-{sc}.wav',rate);off=109 if rate==48000 else 157;n=len(b)-off-32;b=b[off:off+n]
  t=trace(rate,'pass0-K',sc)
  mask=np.zeros(n,bool)
  start_count=0
  for r in t:
   ev=int(r['midi_events']);i=int(r['index'])*block
   if not ev:continue
   for k in ([i,i+block//2] if ev==16 else [i]):
    start_count+=1;mask[max(0,k-int(.002*rate)):min(n,k+int(.005*rate))]=True
  for mode,label in [('K','pass0-K'),('M','pass1-M'),('N','pass2-N')]:
   a,_=pcm(p/f'{rate}-{label}'/f'render-0-8-{sc}.wav',rate);a=a[off+32:off+32+n];d=np.sum((a-b)**2,axis=1);ref=np.sum(b*b,axis=1)
   res.append(dict(rate=rate,scenario=sc,mode=mode,events=start_count,window_samples=int(mask.sum()),samples=n,window_fraction=float(mask.mean()),error_energy_fraction=float(d[mask].sum()/d.sum()),all_rel_error_db=db(d.sum()/ref.sum()),inside_rel_error_db=db(d[mask].sum()/ref[mask].sum()),outside_rel_error_db=db(d[~mask].sum()/ref[~mask].sum())))
save('event-residual-decomposition.csv',res)
for name in ['callbacks','trace-groups','pooled','metrics','parity','comparisons','windows','matched-cohorts','coverage','age-coverage','onset-filter-coverage']:
 shutil.copy2(p/(name+'.csv'),dest)
for name in ['report.json','event-windows.csv']:
 with open(p/name,'rb') as f,gzip.open(dest/(name+'.gz'),'wb',compresslevel=9) as g:shutil.copyfileobj(f,g)
for log in p.glob('*/native-run.log'):
 shutil.copy2(log,dest/(log.parent.name+'.log'))
for mode in 'KMN':
 t=[r for r in res if r['mode']==mode];print(mode,'energy frac',min(r['error_energy_fraction']for r in t),max(r['error_energy_fraction']for r in t),'outside db',min(r['outside_rel_error_db']for r in t),max(r['outside_rel_error_db']for r in t),'windows',min(r['window_fraction']for r in t),max(r['window_fraction']for r in t))
print('verified',len(m),'PCM hashes,',raw,'traces',len(groups),'timing groups,',len(res),'decompositions')
