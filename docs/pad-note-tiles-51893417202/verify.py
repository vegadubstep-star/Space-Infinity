import csv,hashlib,json,pathlib,math,statistics,sys,wave,zipfile
z=pathlib.Path(sys.argv[1]); p=pathlib.Path(sys.argv[2]); prior=json.loads(pathlib.Path(sys.argv[3]).read_text())
assert z.stat().st_size==35290995
assert hashlib.sha256(z.read_bytes()).hexdigest()=="78505324ea6058ccb2934c8e5c1a174e1db931a67be8117af1ebea5189199350"
with zipfile.ZipFile(z) as a:
 assert len(a.namelist())==133 and a.testzip() is None
r=json.loads((p/'report.json').read_text()); rows={}; groups={}; cov={k:0 for k in r['coverage']}
for x in r['parity']:
 i,c,m=x['pass'],x['case'],x['mode']; f=p/f'pass{i}-mode{m}'
 with wave.open(str(f/f'pad-{c}.wav'),'rb') as w:
  fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
  sha=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
 assert fmt==x['format'] and sha==x['pcm']
 assert (f/f'pad-{c}-float-sha.txt').read_text().strip()==x['float']
 assert (f/f'pad-{c}-input.txt').read_text()==x['input']
 old=next(y for y in prior['parity'] if y['case']==c and y['mode']==7 and not y['count'])
 assert all(x[k]==old[k] for k in ('format','pcm','float','input'))
 t=list(csv.DictReader((f/f'pad-{c}-trace.csv').open()))
 assert [int(y['index']) for y in t]==list(range(len(t)))
 summary=next(y for y in csv.DictReader((f/'summary.csv').open()) if int(y['case'])==c)
 assert int(summary['callbacks'])==len(t)
 assert int(summary['peak_active'])==max(int(y['active']) for y in t)==24
 assert int(summary['peak_released'])==max(int(y['released']) for y in t)==24
 assert all(int(summary[k])==0 for k in ('new_calls','new_bytes','delete_calls','tile_invariant_failures'))
 assert int(summary['misses'])==sum(float(y['milliseconds'])>float(y['deadline_ms']) for y in t)
 full=[y for y in t if int(y['active'])==24 and int(y['released'])==16 and int(y['midi_events'])==0]
 assert len(full)==int(summary['full_no_midi'])
 if x['count']:
  for k in cov:cov[k]+=int(summary[k])
  assert int(summary['tile_full_frames'])>0
 else:
  for name,ts in [('all',t),('full24-16-nomidi',full)]:
   groups.setdefault((c,m,name),[]).extend(ts)
assert cov==r['coverage']
for a in r['summary']:
 g=groups[(a['case'],a['mode'],a['group'])]; s=sorted(float(y['milliseconds']) for y in g); d=float(g[0]['deadline_ms'])
 q=lambda p:s[min(len(s)-1,math.ceil(p*len(s))-1)]
 stats={'callbacks':len(s),'mean':statistics.mean(s),'p50':q(.5),'p95':q(.95),'p99':q(.99),'p999':q(.999),'max':s[-1],'deadline':d,'p999_slack':d-q(.999),'worst_slack':d-s[-1],'misses':sum(x>d for x in s)}
 for k,v in stats.items():assert math.isclose(v,a[k],rel_tol=1.e-12,abs_tol=1.e-12),(k,v,a[k])
assert len(r['parity'])==30
print('ZIP/133 CRC, 30 PCM/format and recorded float/input hashes, prior parity, all 30 traces/allocation/coverage and 24 pooled summaries verified')
for m in [7,15]:
 for group in ['all','full24-16-nomidi']:
  g=[a for a in r['summary'] if a['mode']==m and a['group']==group]
  print(m,group,sum(a['callbacks'] for a in g),sum(a['misses'] for a in g))
print(cov)
