"""Analyze verified native evidence after extraction. No acceptance override."""
import pathlib,sys,json,statistics,csv,collections
def load(p):
 return json.loads(p.read_text())
def med(x):return statistics.median(x) if x else None
def perf(path):
 comp=load(path/'realtime/comparison.json')
 print('targeted', {k:comp[k] for k in ('cases','before_deadline_misses','after_deadline_misses','after_failed_cases','median_paired_p99_improvement_percent','allocation_totals')})
 p=path/'realtime/interleaved/comparison.json';a=load(p)
 print('ABBA fields',list(a))
 for k,v in a.items():
  if not isinstance(v,(list,dict)):print(k,v)
 summary=a['summary'];print('ABBA cases',len(summary),'median gains',{k:med([r[k+'_ms_median_gain_percent'] for r in summary]) for k in ['mean','p50','p95','p99','p999','max']},'misses',sum(r['before_total_misses'] for r in summary),sum(r['after_total_misses'] for r in summary))
 for r in summary:
  if r['voices']=='16' and r['notes']=='8' and r['scenario'] in ('13','23'):
   print('ABBA long overlap',*(r[k] for k in ('rate','block','scenario','wave','before_p99_ms_median','after_p99_ms_median','before_p999_ms_median','after_p999_ms_median','before_total_misses','after_total_misses','before_p999_trial_range_ms','after_p999_trial_range_ms')))
 for label in ['before','after']:
  for r in comp['paced_host'][label]:
   print('paced',label,*[r.get(k) for k in ('instances','offscreen_editor','mean_ms','p99_ms','p999_ms','max_ms','compute_misses','late_completion','peak_active','peak_released')])
 rows=list(csv.DictReader(open(path/'realtime/note-pipeline/note-pipeline-native.csv')))
 print('note_pipeline rows',len(rows))
 for mode in sorted({r['mode'] for r in rows}):
  v=[r for r in rows if r['mode']==mode]
  def gains(key):
   return [100*(1-float(r['new_'+key+'_ms'])/float(r['prior_'+key+'_ms'])) for r in v]
  print('mode',mode,'rows',len(v),'parity',collections.Counter(r['parity'] for r in v),'coverage',collections.Counter(r['coverage'] for r in v),
   'mean,p50,p95,p99,p999,max medians',[round(med(gains(k)),3) for k in ['mean','p50','p95','p99','p999','max']],
   'misses',sum(int(r['prior_misses']) for r in v),sum(int(r['new_misses']) for r in v),
   'p99 min max',min(gains('p99')),max(gains('p99')),'share',sum(int(r['memo_shares']) for r in v),'note_frames',sum(int(r['filter_note_frames']) for r in v))
  for r in v:
   print('mode case',*(r[k] for k in ('mode','rate','wave','scenario','initial_filter','prior_p99_ms','new_p99_ms','prior_p999_ms','new_p999_ms','prior_misses','new_misses','prior_active','new_active','memo_shares','filter_note_frames','parity')))
def factory(path,prior):
 cur=load(path/'audit/collection-premium-dry_1.json')
 old=load(prior/'audit/collection-premium-dry_1.json')
 ci={x['metrics']['key']:x for x in cur};oi={x['metrics']['key']:x for x in old}
 keys=set(ci)&set(oi)
 print('factory',len(ci),len(oi),len(keys),'safety',sum(x['passed'] for x in cur),'input same',sum(ci[k]['metrics']['native_input_sha256']==oi[k]['metrics']['native_input_sha256'] for k in keys))
 matches=total=0
 for k in keys:
  a=ci[k]['metrics'];b=oi[k]['metrics']
  for reg,v in a.items():
   if not isinstance(v,dict) or reg not in b:continue
   for ch in ('audio_left_sha256','audio_right_sha256'):
    if ch in v and ch in b[reg]:
     total+=1;matches+=v[ch]==b[reg][ch]
 print('same channel hashes',matches,total)
 print('audit timing keys', [k for k in cur[0]['metrics']['low'] if any(t in k for t in ['callback','deadline','miss'])])
 print('factory nonpasses',[x['name'] for x in cur if not x['passed']])
 print('native tests', [s.strip() for s in (path/'audit/NATIVE_TESTS.txt').read_text().splitlines() if '100% tests passed' in s or 'Total Test time' in s])
if __name__=='__main__':
 path=pathlib.Path(sys.argv[1]);prior=pathlib.Path(sys.argv[2])
 perf(path);factory(path,prior)
