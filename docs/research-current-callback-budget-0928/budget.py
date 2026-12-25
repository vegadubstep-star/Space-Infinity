"""Actual U callbacks: characterize structural deficit, not inferred scheduler timing."""
import csv,pathlib,numpy as np
root=pathlib.Path(__file__).parents[2]/'evidence/full/native-edge-quality/warp-noise-age'
out=pathlib.Path(__file__).parent
rows=[]
for host in (48000,96000):
 for sc in (46,44,51,52,53,54,55,56,57,58):
  for mode,labels in [('N',('pass0-N','pass3-N')),('U',('pass1-U','pass2-U'))]:
   for passlabel in labels:
    path,=(root/f'{host}-{passlabel}').glob(f'callback-trace-{host}-{host//375}-16-8-{sc}-0-*.csv')
    tr=list(csv.DictReader(open(path)));full=[r for r in tr if (r['active'],r['released'],r['midi_events'])==('24','16','0')]
    x=np.array([float(r['milliseconds']) for r in full]);c=np.array([int(r['thread_cycles']) for r in full]);deadline=1000/375
    bad=x>deadline;good=~bad
    rows.append(dict(rate=host,scenario=sc,mode=mode,passlabel=passlabel,n=len(x),misses=int(bad.sum()),mean_ms=x.mean(),p01_ms=np.percentile(x,1),p50_ms=np.percentile(x,50),p999_ms=np.percentile(x,99.9),
      mean_reduction_to_deadline=max(0,1-deadline/x.mean()),p999_reduction_to_deadline=max(0,1-deadline/np.percentile(x,99.9)),p999_reduction_to_half_deadline=max(0,1-deadline/2/np.percentile(x,99.9)),
      median_raw_cycles=float(np.median(c)),median_bad_cycles=float(np.median(c[bad])) if bad.any() else '',median_good_cycles=float(np.median(c[good])) if good.any() else '',
      median_cycles_per_wall_ms=float(np.median(c/x))))
with open(out/'budget.csv','w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
for r in rows:
 if r['mode']=='U' and r['scenario'] in (46,44,54):
  print(r['rate'],r['scenario'],r['passlabel'],r['misses'],r['n'],*(round(r[k],4) for k in ('p01_ms','p50_ms','p999_ms','p999_reduction_to_deadline','p999_reduction_to_half_deadline')))
