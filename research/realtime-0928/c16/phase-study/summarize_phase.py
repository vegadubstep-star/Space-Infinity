import csv, math, statistics as s
from collections import defaultdict
rows=list(csv.DictReader(open('phase-study.csv')))
variants=list(dict.fromkeys(r['variant'] for r in rows))
selectors={'high_detune_full16':lambda r:int(r['taps'])==16 and float(r['detune'])>=.75,
'high_detune_full16_chords':lambda r:int(r['taps'])==16 and float(r['detune'])>=.75 and int(r['notes'])>=4,
'zero_detune':lambda r:float(r['detune'])==0,
'single_note_high_detune':lambda r:int(r['notes'])==1 and float(r['detune'])>=.75}
keys=['body_stereo_delta','body_mono_delta','high_stereo_delta','corr_delta','crest_delta','mono_loss_delta','fund_mono_delta','matched_onset_peak_db','body_side_mid']
with open('phase-summary.csv','w',newline='') as f:
 w=csv.writer(f);w.writerow(['subset','variant','cases']+[k+suffix for k in keys for suffix in ['_min','_median','_max']]+['worst_H2_5_delta','worst_H6_12_delta'])
 for name,select in selectors.items():
  for variant in variants:
   g=[r for r in rows if select(r) and r['variant']==variant];output=[name,variant,len(g)]
   for key in keys:
    vals=[float(r[key]) for r in g if math.isfinite(float(r[key]))]
    output.extend([f'{fn(vals):.6f}' if vals else '' for fn in (min,s.median,max)])
   for a,b in [(2,5),(6,12)]:
    vals=[float(r[f'h{i}_delta']) for i in range(a,b+1) for r in g if math.isfinite(float(r[f'h{i}_delta']))]
    output.append(f'{min(vals):.6f}' if vals else '')
   w.writerow(output)
