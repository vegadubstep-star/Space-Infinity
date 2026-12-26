import csv,hashlib,json,pathlib,math,statistics,sys,wave,zipfile
z=pathlib.Path(sys.argv[1]); p=pathlib.Path(sys.argv[2]); prior=json.loads(pathlib.Path(sys.argv[3]).read_text())
assert z.stat().st_size==42362037
assert hashlib.sha256(z.read_bytes()).hexdigest()=="b41a27b5f144ab7dd421475ff855be5339027f0f997a9bbd49af62f6063b9f78"
with zipfile.ZipFile(z) as a:
 assert len(a.namelist())==159 and a.testzip() is None
r=json.loads((p/'report.json').read_text()); rows={}; groups={}; cov={k:0 for k in r['coverage']}; own={k:0 for k in r['owned_coverage']}; verified=0; wide={k:0 for k in r["wide_coverage"]}
for x in r['parity']:
 i,c,m=x['pass'],x['case'],x['mode']; f=p/f'pass{i}-mode{m}'
 with wave.open(str(f/f'pad-{c}.wav'),'rb') as w:
  fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
  sha=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
 assert fmt==x['format'] and sha==x['pcm']
 assert (f/f'pad-{c}-float-sha.txt').read_text().strip()==x['float']
 assert (f/f'pad-{c}-input.txt').read_text()==x['input']
 old=next(y for y in prior['parity'] if y['case']==c and y['mode']==63 and not y['count'])
 assert all(x[k]==old[k] for k in ('format','pcm','float','input'))
 t=list(csv.DictReader((f/f'pad-{c}-trace.csv').open()))
 assert [int(y['index']) for y in t]==list(range(len(t)))
 summary=next(y for y in csv.DictReader((f/'summary.csv').open()) if int(y['case'])==c)
 assert int(summary['callbacks'])==len(t)
 assert int(summary['peak_active'])==max(int(y['active']) for y in t)==24
 assert int(summary['peak_released'])==max(int(y['released']) for y in t)==24
 assert all(int(summary[k])==0 for k in ('new_calls','new_bytes','delete_calls','tile_invariant_failures'))
 assert all(int(summary[k])==0 for k in ('worker_new','worker_bytes','worker_delete'))
 assert int(summary['misses'])==sum(float(y['milliseconds'])>float(y['deadline_ms']) for y in t)
 full=[y for y in t if int(y['active'])==24 and int(y['released'])==16 and int(y['midi_events'])==0]
 assert len(full)==int(summary['full_no_midi'])
 assert sum(float(y['milliseconds'])>float(y['deadline_ms']) for y in full)==int(summary['full_misses'])
 verified+=1
 if m in (63,127,255) and int(summary['owned_tiles']):
  assert int(summary['worker_threads'])==3 and int(summary['worker_done'])>0
  assert int(summary['accepted'])==int(summary['caller_claimed'])+int(summary['worker_done'])
  assert int(summary['duplicates'])==int(summary['worker_cancelled'])
 if x['count']:
  for k in cov:cov[k]+=int(summary[k])
  for k in own:own[k]+=int(summary[k])
  assert int(summary['tile_full_frames'])>0
  for k in wide:
   if k in ('wide_max_length','wide_payload_bytes'): wide[k]=max(wide[k],int(summary[k]))
   else: wide[k]+=int(summary[k])
  if int(summary['owned_tiles']):
   assert int(summary['wide_full_frames'])>0 and int(summary['wide_tiles'])==int(summary['signals'])==int(summary['wide_published'])
 else:
  for name,ts in [('all',t),('full24-16-nomidi',full)]:
   groups.setdefault((c,m,name),[]).extend(ts)
assert cov==r['coverage']
for k in cov:
 if k not in ('note_tiles','frame_groups'): assert cov[k]==prior['coverage'][k], (k,cov[k],prior['coverage'][k])
assert own==r['owned_coverage']
assert wide==r['wide_coverage'], (wide,r['wide_coverage'])
for a in r['summary']:
 g=groups[(a['case'],a['mode'],a['group'])]; s=sorted(float(y['milliseconds']) for y in g); d=float(g[0]['deadline_ms'])
 q=lambda p:s[min(len(s)-1,math.ceil(p*len(s))-1)]
 stats={'callbacks':len(s),'mean':statistics.mean(s),'p50':q(.5),'p95':q(.95),'p99':q(.99),'p999':q(.999),'max':s[-1],'deadline':d,'p999_slack':d-q(.999),'worst_slack':d-s[-1],'misses':sum(x>d for x in s)}
 for k,v in stats.items():assert math.isclose(v,a[k],rel_tol=1.e-12,abs_tol=1.e-12),(k,v,a[k])
assert len(r['parity'])==verified==36
assert len(r['summary'])==36
print('ZIP/159 CRC, 36 PCM/format and recorded float/input hashes, prior parity, all 36 traces/allocation/coverage and 36 pooled summaries verified')
for m in [63,127,255]:
 for group in ['all','full24-16-nomidi']:
  g=[a for a in r['summary'] if a['mode']==m and a['group']==group]
  print(m,group,sum(a['callbacks'] for a in g),sum(a['misses'] for a in g))
print(cov);print(own);print(wide)
