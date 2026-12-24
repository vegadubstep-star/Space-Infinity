import csv,pathlib,collections,hashlib,wave,numpy as np,shutil,gzip
root=pathlib.Path('evidence/full/native-edge-quality/warp-partial')
out=pathlib.Path('next/commit/docs/warp-partial-51673656549');out.mkdir(parents=True,exist_ok=True)
def read(p):
 with p.open(newline='') as f:return list(csv.DictReader(f))
def save(n,rs):
 with (out/n).open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(rs[0]));w.writeheader();w.writerows(rs)
def stats(rs):
 a=np.array([float(t['milliseconds']) for t in rs]);c=np.array([float(t['thread_cycles']) for t in rs]);d=8/3
 return dict(n=len(a),mean_ms=a.mean(),p50_ms=np.percentile(a,50),p95_ms=np.percentile(a,95),p99_ms=np.percentile(a,99),p999_ms=np.percentile(a,99.9),max_ms=a.max(),p999_slack_ms=d-np.percentile(a,99.9),worst_slack_ms=d-a.max(),misses=int((a>d).sum()),median_raw_cycles=np.median(c))
pooled=[];groups=[];matched=[];parity=[]
for rate in (48000,96000):
 for sc in (44,46,47,48,49):
  hashes=[]
  for mode in ('D','F','S'):
   combined=[]
   for k in range(1,2 if mode=='S' else 3):
    p=root/f'1-{rate}-{mode}{k}'
    rr=[r for r in read(p/'callbacks.csv') if int(r['scenario'])==sc];assert len(rr)==1
    for key,val in dict(rate=rate,block=rate//375,voices=16,notes=8,callbacks=2250,peak_active=24,peak_released=16,final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(rr[0][key])==val
    with wave.open(str(p/f'render-0-8-{sc}.wav'),'rb') as f:
     assert (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())==(rate,2,3,rate*6)
     h=hashlib.sha256(f.readframes(f.getnframes())).hexdigest()
    hashes.append(h);parity.append(dict(rate=rate,scenario=sc,mode=mode,repeat=k,pcm_sha256=h))
    files=list(p.glob(f'callback-trace-{rate}-{rate//375}-16-8-{sc}-0-*.csv'));assert len(files)==1
    rows=read(files[0]);assert len(rows)==2250;combined+=rows
    assert sum(float(t['milliseconds'])>8/3 for t in rows)==int(rr[0]['misses'])
    full=[t for t in rows if (t['active'],t['released'],t['midi_events'])==('24','16','0')];assert len(full)==2111
    for name,rs in [('all',rows),('full_no_midi',full)]:groups.append(dict(rate=rate,scenario=sc,mode=mode,repeat=k,group=name,**stats(rs)))
    gg=collections.defaultdict(list)
    for t in rows:gg[(t['active'],t['released'],t['midi_events'])].append(t)
    for key,rs in gg.items():
     late=[t for t in rs if float(t['milliseconds'])>8/3];peer=[t for t in rs if float(t['milliseconds'])<=8/3]
     if not late:continue
     def med(x,k):return float(np.median([float(t[k]) for t in x])) if x else None
     matched.append(dict(rate=rate,scenario=sc,mode=mode,repeat=k,active=key[0],released=key[1],midi_events=key[2],miss=len(late),on_time=len(peer),miss_median_wall=med(late,'milliseconds'),peer_median_wall=med(peer,'milliseconds'),miss_median_raw_cycles=med(late,'thread_cycles'),peer_median_raw_cycles=med(peer,'thread_cycles')))
   full=[t for t in combined if (t['active'],t['released'],t['midi_events'])==('24','16','0')]
   for name,rs in [('all',combined),('full_no_midi',full)]:pooled.append(dict(rate=rate,scenario=sc,mode=mode,group=name,**stats(rs)))
  assert len(set(hashes))==1,(rate,sc,hashes)
srows=read(root/'stationary-parity.csv'); assert len(srows)==168
for r in srows:
 p=root/f'stationary-{r["mode"]}'/'warp-reference'/r['file']
 ref=root/'stationary-S'/'warp-reference'/r['file']
 # check exact independently from extracted audio
 def pcm(p):
  with wave.open(str(p),'rb') as f:return (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes()),hashlib.sha256(f.readframes(f.getnframes())).hexdigest()
 assert pcm(p)==pcm(ref);assert pcm(p)[1]==r['sha256']
for n,rr in [('pooled.csv',pooled),('trace-groups-recomputed.csv',groups),('matched-miss-groups.csv',matched),('stress-parity-recomputed.csv',parity)]:save(n,rr);print(n,len(rr))
for n in ('callbacks.csv','coverage.csv','stationary-parity.csv','steps.csv','stress-metrics.csv','stress-parity.csv','trace-groups.csv'):shutil.copy2(root/n,out/n)
with gzip.open(out/'report.json.gz','wb') as f:f.write((root/'report.json').read_bytes())
with gzip.open(out/'job.log.gz','wb') as f:f.write(pathlib.Path('evidence/job.log').read_bytes())
for r in pooled:
 if r['group']=='all': print(r['rate'],r['scenario'],r['mode'],*[round(r[k],5) for k in ('mean_ms','p999_ms','max_ms')],r['misses'])
