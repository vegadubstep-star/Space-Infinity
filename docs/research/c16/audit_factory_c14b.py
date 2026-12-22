"""Produce a factual preset-level triage CSV from verified actual native evidence.
Do not interpret tone outliers as defects or legacy PASS as timing pass.
"""
import csv,json,statistics,sys
from pathlib import Path
root=Path(sys.argv[1]);data=json.loads((root/'audit/collection-premium-dry_1.json').read_text())
assert len(data)==119 and all(x['passed'] for x in data)
fields=['name','key','category','fixture','input_sha256','audio_left_sha256','audio_right_sha256','mean_callback_realtime_pct','max_callback_ms','observed_warm_max_over_nominal_256_budget','body_to_presence_db','correlation','mono_loss_db','centroid_hz','lufs','true_peak_4x','rms']
rows=[]
for x in data:
 m=x['metrics']
 for fixture in ['low','mid','high','chord','wet_mid']:
  if fixture not in m:continue
  z=m[fixture]
  row=dict(name=x['name'],key=m['key'],category=m['category'],fixture=fixture,
           input_sha256=m['native_input_sha256'],**{f:z.get(f) for f in fields if f in z})
  row['observed_warm_max_over_nominal_256_budget']=None if 'max_callback_ms' not in z else z['max_callback_ms']>256/48
  rows.append(row)
with open(sys.argv[2],'w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=fields);w.writeheader();w.writerows(rows)
chords=[r for r in rows if r['fixture']=='chord']
for cat in sorted(set(r['category'] for r in chords)):
 g=[r for r in chords if r['category']==cat]
 print(cat,len(g),'median mean %',statistics.median(r['mean_callback_realtime_pct'] for r in g),'warm max over 5.333 ms',sum(r['observed_warm_max_over_nominal_256_budget'] for r in g),'mean > deadline',sum(r['mean_callback_realtime_pct']>100 for r in g), 'lowest body',min((r['body_to_presence_db'],r['name']) for r in g))
print('Total sections',len(rows),'audio hashes',2*len(rows))
