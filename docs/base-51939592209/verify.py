"""Independent verification of ordinary rate-probe diagnostic artifact, not release qualification."""
import csv, hashlib, io, json, math, re, statistics, sys, zipfile
from collections import defaultdict, Counter
from pathlib import Path
p=Path(sys.argv[1]); dst=Path(sys.argv[2])
dst.mkdir(parents=True,exist_ok=True)
h=hashlib.sha256()
with p.open('rb') as f:
 for b in iter(lambda:f.read(1<<20),b''): h.update(b)
assert p.stat().st_size==485091968 and h.hexdigest()=='596e78be1de2f452def33a83998b146e9175f9a665e3bc962df939b073e06c74'
root='native-edge-quality/'
def quantile(x,p):
 q=(len(x)-1)*p;i=int(q);return x[i]+(x[min(i+1,len(x)-1)]-x[i])*(q-i)
with zipfile.ZipFile(p) as z:
 assert len(z.infolist())==2563 and z.testzip() is None
 report=json.loads(z.read(root+'rate-report.json'))
 assert report['diagnostic_only'] and len(report['cases'])==31 and len(report['order'])==24
 keys=('rate','block','voices','notes','scenario','wave','detune')
 pooled=defaultdict(list); stats=[]; callbacks=0; trace_count=0; alloc=0; full_samples=0; full_misses=0
 for repeat,factor in enumerate(report['order']):
  prefix=root+f'pass{repeat}-{factor}/'
  rows=list(csv.DictReader(io.StringIO(z.read(prefix+'callbacks.csv').decode())))
  assert len(rows)==31
  bykey={tuple(float(r[k]) for k in keys):r for r in rows}
  for name in sorted(n for n in z.namelist() if n.startswith(prefix+'callback-trace-') and n.endswith('.csv')):
   ix=int(name.rsplit('-',1)[-1][:-4])
   r=rows[ix]
   # filenames contain detune as thousandths and wet bit; the numeric index identifies the source row.
   expected=tuple(int(float(r[k])) for k in ('rate','block','voices','notes','scenario','wave'))
   match=re.fullmatch(r'callback-trace-(\d+)-(\d+)-(\d+)-(\d+)-(\d+)-(-?\d+)-(\d+)-(\d+)-(\d+)\.csv',name.split('/')[-1])
   assert match and tuple(map(int,match.groups()[:6]))==expected,(name,expected)
   assert int(match.group(8))==round(float(r['detune'])*1000)
   trace=list(csv.DictReader(io.StringIO(z.read(name).decode())))
   assert len(trace)==int(r['callbacks']) and [int(t['index']) for t in trace]==list(range(len(trace)))
   tvals=[float(t['milliseconds']) for t in trace]; deadlines=[float(t['deadline_ms']) for t in trace]
   assert all(math.isfinite(t) and t>=0 for t in tvals)
   misses=sum(t>d for t,d in zip(tvals,deadlines))
   assert misses==int(r['misses']),(name,misses,r['misses'])
   assert math.isclose(statistics.mean(tvals),float(r['mean_ms']),rel_tol=1e-5,abs_tol=1e-6)
   assert math.isclose(max(tvals),float(r['max_ms']),rel_tol=1e-5,abs_tol=1e-6)
   a=[int(t['active']) for t in trace]; rel=[int(t['released']) for t in trace]
   assert max(a)==int(r['peak_active']) and max(rel)==int(r['peak_released'])
   full=[(t,d) for t,d,x,y,u in zip(tvals,deadlines,a,rel,trace) if x==24 and y>=16 and int(u['midi_events'])==0]
   full_samples+=len(full);full_misses+=sum(t>d for t,d in full)
   alloc+=int(r['new_calls'])+int(r['delete_calls']);callbacks+=len(trace);trace_count+=1
   key=tuple(float(r[k]) for k in keys)
   pooled[factor,key].append((r,trace))
 assert trace_count==744
 for case in report['cases']:
  key=tuple(float(case[k]) for k in keys)
  for factor,record in case['factors'].items():
   repeatrows=pooled[factor,key];assert len(repeatrows)==2
   tvals=sorted(float(t['milliseconds']) for r,trace in repeatrows for t in trace)
   miss=sum(float(t['milliseconds'])>float(t['deadline_ms']) for r,trace in repeatrows for t in trace)
   assert miss==record['misses'] and len(tvals)==record['callbacks']
   assert math.isclose(max(tvals),record['maximum_ms'],rel_tol=1e-5,abs_tol=1e-6)
   stats.append(dict(factor=factor,**{k:case[k] for k in keys},callbacks=len(tvals),misses=miss,mean_ms=statistics.mean(tvals),p50_ms=quantile(tvals,.5),p95_ms=quantile(tvals,.95),p999_ms=quantile(tvals,.999),max_ms=max(tvals),deadline_ms=record['deadline_ms'],peak_active=max(record['peak_active']),peak_released=max(record['peak_released']),tracked_allocations=record['tracked_allocations']))
 with (dst/'pooled.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(stats[0]));w.writeheader();w.writerows(stats)
 f=json.loads(z.read('audit/collection-premium-dry_1.json'))
 assert len(f)==119 and len({x['id'] for x in f})==119 and all(x['passed'] and not x['failures'] for x in f)
 assert len({x['metrics']['native_input_sha256'] for x in f})==119
 factory=[]
 for x in sorted(f,key=lambda x:x['id']):
  m=x['metrics']; d=dict(id=x['id'],name=x['name'],category=m['category'],native_input_sha256=m['native_input_sha256'])
  for reg in ('low','mid','high','wet_mid'):
   for k in ('finite','rms','peak','dc','max_sample_step','correlation','mono_loss_db','body_to_presence_db','mean_callback_realtime_pct','max_callback_ms'):
    d[reg+'_'+k]=m[reg].get(k)
  factory.append(d)
 with (dst/'factory.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(factory[0]));w.writeheader();w.writerows(factory)
 audio=[]
 for case in report['audio']:
  for factor,a in case['alternatives'].items():
   d=a['delta_from_4x'];audio.append(dict(file=case['file'],factor=factor,review_flags=';'.join(a['review_flags']),rms_dbfs=d['rms_dbfs'],mono_energy_relative_db=d['mono_energy_relative_db'],stereo_corr=d['stereo_corr'],max_sample_step=d['max_sample_step'],**d['relative_band_db']))
 with (dst/'audio-deltas.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(audio[0]));w.writeheader();w.writerows(audio)
 for name in ('audit/NATIVE_TESTS.txt','audit/NATIVE_TEST_DETAILS.txt','audit/FACTORY_AUDIO_AUDIT.txt'):
  (dst/name.split('/')[-1]).write_bytes(z.read(name))
 summary={'artifact_size':p.stat().st_size,'sha256':h.hexdigest(),'crc_members':len(z.infolist()),'machine':report['machine'],'processor':report['processor'],'trace_count':trace_count,'callbacks':callbacks,'allocation_plus_deletion_events':alloc,'full24_release16_no_midi':full_samples,'full24_misses':full_misses,'factory_passed':119,'audio_fixtures':len(report['audio']),'factors':{}}
 for factor in dict.fromkeys(report['order']):
  arr=[s for s in stats if s['factor']==factor]
  summary['factors'][factor]={'callbacks':sum(s['callbacks'] for s in arr),'misses':sum(s['misses'] for s in arr),'deadline_pass_cases':sum(s['misses']==0 for s in arr),'audio_review_cases':sum(bool(a['review_flags']) for a in audio if a['factor']==factor)}
 (dst/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
 print(json.dumps(summary,indent=2))
