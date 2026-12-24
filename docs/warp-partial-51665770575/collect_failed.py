import csv, pathlib, re, collections, hashlib, wave, numpy as np
root=pathlib.Path('evidence/full/native-edge-quality/warp-partial')
out=pathlib.Path('next/commit/docs/warp-partial-51665770575')
def read(p):
 with p.open(newline='') as f:return list(csv.DictReader(f))
def save(n,rr):
 with (out/n).open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(rr[0]));w.writeheader();w.writerows(rr)
def stats(rs):
 a=np.array([float(t['milliseconds']) for t in rs]);c=np.array([float(t['thread_cycles']) for t in rs]);d=8/3
 return dict(n=len(a),mean_ms=a.mean(),p50_ms=np.percentile(a,50),p95_ms=np.percentile(a,95),p99_ms=np.percentile(a,99),p999_ms=np.percentile(a,99.9),max_ms=a.max(),p999_slack_ms=d-np.percentile(a,99.9),worst_slack_ms=d-a.max(),misses=int((a>d).sum()),median_raw_cycles=np.median(c))
pooled=[];groups=[];matched=[];callbacks=[];parity=[];routes=[]
for sc in (44,46,47,48,49):
 hashes=[]
 for mode in ('D','E','S'):
  combined=[]
  for k in range(1,2 if mode=='S' else 3):
   label=f'{mode}{k}';p=root/f'1-48000-{label}'
   rr=[r for r in read(p/'callbacks.csv') if int(r['scenario'])==sc];assert len(rr)==1
   r=rr[0]
   for key,val in dict(rate=48000,block=128,voices=16,notes=8,callbacks=2250,peak_active=24,peak_released=16,final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[key])==val
   callbacks.append(dict(mode=mode,repeat=k,**r))
   with wave.open(str(p/f'render-0-8-{sc}.wav'),'rb') as f:
    assert (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())==(48000,2,3,288000)
    h=hashlib.sha256(f.readframes(f.getnframes())).hexdigest()
   hashes.append(h);parity.append(dict(scenario=sc,mode=mode,repeat=k,rate=48000,frames=288000,pcm_sha256=h))
   files=list(p.glob(f'callback-trace-48000-128-16-8-{sc}-0-*.csv'));assert len(files)==1
   rows=read(files[0]);assert len(rows)==2250;combined+=rows
   full=[t for t in rows if (t['active'],t['released'],t['midi_events'])==('24','16','0')];assert len(full)==2111
   for name,rs in [('all',rows),('full_no_midi',full)]:groups.append(dict(scenario=sc,mode=mode,repeat=k,group=name,**stats(rs)))
   gg=collections.defaultdict(list)
   for t in rows:gg[(t['active'],t['released'],t['midi_events'])].append(t)
   for key,rs in gg.items():
    late=[t for t in rs if float(t['milliseconds'])>8/3];peer=[t for t in rs if float(t['milliseconds'])<=8/3]
    if not late:continue
    def med(x,k):return float(np.median([float(t[k]) for t in x])) if x else None
    matched.append(dict(scenario=sc,mode=mode,repeat=k,active=key[0],released=key[1],midi_events=key[2],miss=len(late),on_time=len(peer),miss_median_wall=med(late,'milliseconds'),peer_median_wall=med(peer,'milliseconds'),miss_median_raw_cycles=med(late,'thread_cycles'),peer_median_raw_cycles=med(peer,'thread_cycles')))
  full=[t for t in combined if (t['active'],t['released'],t['midi_events'])==('24','16','0')]
  for name,rs in [('all',combined),('full_no_midi',full)]:pooled.append(dict(scenario=sc,mode=mode,group=name,**stats(rs)))
 assert len(set(hashes))==1,(sc,hashes)
for mode in ('D','E'):
 p=root/f'count-1-48000-{mode}'
 log=(p/'native-run.log').read_text()
 def counts(k,n):
  return {int(sc):tuple(map(int,v)) for sc,*v in re.findall(k+','+'(\\d+)'+n*',(\\d+)',log)}
 warp=counts('CLEAN_WARP_ROUTE_COUNTS',4);packet=counts('CLEAN_WARP_PACKET_COUNTS',2);slew=counts('QA_WARP_CONTROL_COUNTS',6)
 for r in read(p/'legacy-dependencies-routes.csv'):
  sc=int(r['scenario']);a,b,c,d=warp[sc];h,k=packet[sc];s1,a1,c1,s2,a2,c2=slew[sc]
  assert (a,b,c,d)==(0,0,6769664,6769664)
  assert (s1,a1,c1,s2,a2,c2)==((0,0,0,0,0,0) if sc==46 else (562,53952,562,562,53952,562))
  expected=(mode=='D' and sc==44) or (mode=='E' and sc in (44,47,48))
  assert int(r['shared_frames'])==(288000 if expected else 0)
  assert int(r['prepared_note_visits'])==(6769664 if expected else 0)
  assert int(r['local_cutoff_frames'])==int(r['cutoff_cohort_hits'])==0
  routes.append(dict(mode=mode,**r,mirror_scalar=a,pwm_scalar=b,mirror_full16=c,pwm_full16=d,packet_hits=h,packet_builds=k,mirror_starts=s1,mirror_advance=a1,mirror_complete=c1,pwm_starts=s2,pwm_advance=a2,pwm_complete=c2))
 (out/f'count-{mode}.log').write_text(log)
for n,rr in [('callbacks.csv',callbacks),('pooled.csv',pooled),('trace-groups.csv',groups),('matched-miss-groups.csv',matched),('stress-parity.csv',parity),('coverage.csv',routes)]:save(n,rr);print(n,len(rr))
