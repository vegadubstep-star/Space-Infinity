import csv,statistics as s,collections as c
metrics=['mean_ms','p50_ms','p95_ms','p99_ms','p999_ms','max_ms']
for label in ['deep','matrix']:
 rows=list(csv.DictReader(open('callback-'+label+'.csv')))
 groups=c.defaultdict(dict)
 for r in rows:
  k=tuple(int(r[a]) for a in ['rate','buffer','table_mask'])
  groups[k][(int(r['pair']),int(r['method']))]=r
 assert len(rows)==len(groups)*8
 fields=['rate','buffer','table_mask','deadline_ms','baseline_misses','candidate_misses','blocks_per_method','active_note_frames','release_note_frames','retirements']+[f'{m}_{x}' for m in metrics for x in ['base_median','cand_median','paired_gain_pct','min_gain_pct','max_gain_pct']]+['baseline_worst_ms','candidate_worst_ms','baseline_worst_slack_ms','candidate_worst_slack_ms']
 out=[]
 for k,g in sorted(groups.items()):
  a=[g[i,0] for i in range(4)];b=[g[i,4] for i in range(4)]
  for x,y in zip(a,b):
   assert all(x[n]==y[n] for n in ['active_note_frames','release_note_frames','retirements','tail_frames','blocks'])
  dl=k[1]*1000/k[0]
  z=dict(zip(fields[:4],[*k,dl]))
  z.update(baseline_misses=sum(int(r['misses']) for r in a),candidate_misses=sum(int(r['misses']) for r in b),blocks_per_method=sum(int(r['blocks']) for r in a),active_note_frames=sum(int(r['active_note_frames']) for r in a),release_note_frames=sum(int(r['release_note_frames']) for r in a),retirements=sum(int(r['retirements']) for r in a))
  for m in metrics:
   u=[float(r[m]) for r in a];v=[float(r[m]) for r in b];gain=[100*(1-y/x) for x,y in zip(u,v)]
   z.update({m+'_'+j:t for j,t in zip(['base_median','cand_median','paired_gain_pct','min_gain_pct','max_gain_pct'],[s.median(u),s.median(v),s.median(gain),min(gain),max(gain)])})
  z.update(baseline_worst_ms=max(float(r['max_ms']) for r in a),candidate_worst_ms=max(float(r['max_ms']) for r in b));z['baseline_worst_slack_ms']=dl-z['baseline_worst_ms'];z['candidate_worst_slack_ms']=dl-z['candidate_worst_ms']
  out.append(z)
 with open('callback-'+label+'-summary.csv','w') as f:
  w=csv.DictWriter(f,fields);w.writeheader();w.writerows(out)
 print(label,len(groups),'cases',sum(x['blocks_per_method'] for x in out),'blocks per method; misses',sum(x['baseline_misses'] for x in out),sum(x['candidate_misses'] for x in out),'cases with candidate misses',sum(x['candidate_misses']>0 for x in out))
 print('median paired p50/p95/p99/p999/max gains',*[round(s.median(x[m+'_paired_gain_pct'] for x in out),2) for m in metrics[1:]])
 if label=='deep':
  for x in out:print(x['rate'],x['table_mask'],*[round(x[m+'_'+j],3) for m in ['p50_ms','p999_ms','max_ms'] for j in ['base_median','cand_median']],x['baseline_misses'],x['candidate_misses'],round(x['candidate_worst_slack_ms'],3))
