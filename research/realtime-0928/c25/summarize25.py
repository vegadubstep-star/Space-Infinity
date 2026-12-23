import csv, statistics as st, collections as c, pathlib
metrics=['mean_ms','p50_ms','p95_ms','p99_ms','p999_ms','max_ms']
for p in sorted(pathlib.Path('.').glob('*.csv')):
 if p.name.endswith('-raw.csv') or p.name.endswith('-summary.csv'):continue
 rows=list(csv.DictReader(p.open()))
 if not rows or 'method' not in rows[0]:continue
 groups=c.defaultdict(dict)
 for r in rows:
  k=tuple(int(r[a]) for a in ['rate','buffer','table_mask'])
  groups[k][(int(r['pair']),int(r['method']))]=r
 m=next(int(r['method']) for r in rows if r['method']!='4')
 fields=['rate','buffer','table_mask','method','deadline_ms','baseline_misses','candidate_misses','blocks_per_method','active_note_frames','release_note_frames','retirements','tail_frames']+[f'{key}_{x}' for key in metrics for x in ['base_median','cand_median','paired_gain_pct','min_gain_pct','max_gain_pct']]+['baseline_worst_ms','candidate_worst_ms','baseline_worst_slack_ms','candidate_worst_slack_ms']
 out=[]
 for k,g in sorted(groups.items()):
  a=[g[i,4] for i in range(4)];b=[g[i,m] for i in range(4)]
  for x,y in zip(a,b):
   assert all(x[n]==y[n] for n in ['active_note_frames','release_note_frames','retirements','tail_frames','blocks'])
  dl=k[1]*1000/k[0];z=dict(zip(fields[:5],[*k,m,dl]))
  z.update(baseline_misses=sum(int(r['misses']) for r in a),candidate_misses=sum(int(r['misses']) for r in b),blocks_per_method=sum(int(r['blocks']) for r in a),**{k:sum(int(r[k]) for r in a) for k in ['active_note_frames','release_note_frames','retirements','tail_frames']})
  for key in metrics:
   u=[float(r[key]) for r in a];v=[float(r[key]) for r in b];gain=[100*(1-y/x) for x,y in zip(u,v)]
   z.update({key+'_'+j:t for j,t in zip(['base_median','cand_median','paired_gain_pct','min_gain_pct','max_gain_pct'],[st.median(u),st.median(v),st.median(gain),min(gain),max(gain)])})
  z.update(baseline_worst_ms=max(float(r['max_ms']) for r in a),candidate_worst_ms=max(float(r['max_ms']) for r in b));z['baseline_worst_slack_ms']=dl-z['baseline_worst_ms'];z['candidate_worst_slack_ms']=dl-z['candidate_worst_ms']
  out.append(z)
 with p.with_name(p.stem+'-summary.csv').open('w') as f:
  w=csv.DictWriter(f,fields);w.writeheader();w.writerows(out)
 print(p.name,len(groups),'cases',sum(x['blocks_per_method'] for x in out),'blocks per method; misses',sum(x['baseline_misses'] for x in out),sum(x['candidate_misses'] for x in out),'cases with candidate misses',sum(x['candidate_misses']>0 for x in out))
 print('median paired p50/p95/p99/p999/max gains',*[round(st.median(x[key+'_paired_gain_pct'] for x in out),2) for key in metrics[1:]])
 if p.name.startswith('deep'):
  for x in out:print(x['rate'],*[round(x[key+'_'+j],3) for key in metrics[1:] for j in ['base_median','cand_median']],x['baseline_misses'],x['candidate_misses'],round(x['candidate_worst_slack_ms'],3))
 # paired RAW workload equality exactly including every callback note/tail count
 raw=p.with_name(p.stem+'-raw.csv')
 if raw.exists():
  state={}
  for r in csv.DictReader(raw.open()):
   k=tuple(r[a] for a in ['rate','notes','table_mask','buffer','events','pair','block'])
   q=tuple(r[a] for a in ['active_frames','released_frames','retirements','tail_frames'])
   if k in state:assert q==state.pop(k)
   else:state[k]=q
  assert not state
  print('raw per-callback workload parity passed')
