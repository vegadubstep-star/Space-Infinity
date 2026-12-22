import csv,math,statistics
f=list(csv.DictReader(open('sample-loop-pitch.csv')))
keynames=['rate','source_rate','fixture','loop_ms','pitch_ratio','reverse']
key=lambda r:tuple(r[k] for k in keynames)
a={key(r):r for r in f if r['mode']=='0'}
def db(x,y):return 20*math.log10(max(1e-30,float(x))/max(1e-30,float(y)))
metrics=['proxy_seam_max_step','proxy_seam_max_accel','proxy_rms','seam_max_step','seam_max_accel']
selectors={**{f'pitch_{p}x_nonzero_interior':lambda r,p=p:float(r['pitch_ratio'])==p and int(r['proxy_interior_samples'])>0 for p in [2,4,8]},
**{f'length_{l}ms_high_pitch':lambda r,l=l:float(r['loop_ms'])==l and float(r['pitch_ratio'])>=2 for l in [10,70,190]}}
with open('sample-pitch-summary.csv','w',newline='') as fh:
 w=csv.writer(fh);w.writerow(['subset','mode','cases']+[m+k for m in metrics+['period_percent'] for k in ['_min','_median','_max']])
 for name,selector in selectors.items():
  for m in range(1,5):
   result=[[] for _ in range(len(metrics)+1)]
   for r in f:
    if int(r['mode'])!=m or int(r['fixture'])==0 or not selector(r):continue
    b=a[key(r)]
    if int(r['proxy_seam_samples'])==0 or int(b['proxy_seam_samples'])==0:continue
    for values,metric in zip(result,metrics):values.append(db(r[metric],b[metric]))
    result[-1].append(100*(float(r['period_output_ms'])/float(b['period_output_ms'])-1))
   w.writerow([name,m,len(result[0])]+[f'{fn(v):.6f}' if v else '' for v in result for fn in (min,statistics.median,max)])
