import csv, hashlib, json, pathlib, math, statistics, sys, wave, zipfile
z,p,prior=map(pathlib.Path,sys.argv[1:4])
old=json.loads(prior.read_text())
assert z.stat().st_size==95860794
assert hashlib.sha256(z.read_bytes()).hexdigest()=="c4912ef85fcc96b4f14456ff259a364caab6859644b1df7f05318a80aab18677"
with zipfile.ZipFile(z) as a:
 assert len(a.namelist())==232 and a.testzip() is None
r=json.loads((p/'report.json').read_text()); groups={}; cov={k:0 for k in r['coverage']}
for x in r['parity']:
 i,c,m=x['pass'],x['case'],x['mode']; f=p/f'pass{i}-mode{m}'
 with wave.open(str(f/f'pad-{c}.wav'),'rb') as w:
  fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
  sha=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
 assert fmt==x['format'] and sha==x['pcm']
 raw=(f/f'pad-{c}-host.f32').read_bytes()
 assert len(raw)==fmt[1]*fmt[3]*4
 assert hashlib.sha256(raw).hexdigest()==x['float']==(f/f'pad-{c}-float-sha.txt').read_text().strip()
 assert (f/f'pad-{c}-input.txt').read_text()==x['input']
 assert (f/f'pad-{c}-phase-control-hash.txt').read_text().strip()==x['phase_control']
 prior=next(y for y in old['parity'] if y['case']==c and y['mode']==255 and not y['count'])
 assert all(x[k]==prior[k] for k in ('format','pcm','float','input','phase_control'))
 t=list(csv.DictReader((f/f'pad-{c}-trace.csv').open()))
 assert [int(y['index']) for y in t]==list(range(len(t)))
 s=next(y for y in csv.DictReader((f/'summary.csv').open()) if int(y['case'])==c)
 assert int(s['callbacks'])==len(t)
 for k in ('active','released'): assert int(s['peak_'+k])==max(int(y[k]) for y in t)==24
 assert all(int(s[k])==0 for k in ('new_calls','new_bytes','delete_calls','tile_invariant_failures','worker_new','worker_bytes','worker_delete'))
 assert int(s['misses'])==sum(float(y['milliseconds'])>float(y['deadline_ms']) for y in t)
 full=[y for y in t if int(y['active'])==24 and int(y['released'])==16 and int(y['midi_events'])==0]
 assert len(full)==int(s['full_no_midi'])
 assert sum(float(y['milliseconds'])>float(y['deadline_ms']) for y in full)==int(s['full_misses'])
 if int(s['owned_tiles']):
  assert int(s['accepted'])==int(s['caller_claimed'])+int(s['worker_done'])
  assert int(s['duplicates'])==int(s['worker_cancelled'])
 if x['count']:
  for k in cov:cov[k]+=int(s[k])
  assert int(s['tile_full_frames'])>0
  assert int(s['compact_full_frames'])>0
  if c==3:assert int(s['custom_wide_tiles'])==int(s['pinned_tiles'])>0
 else:
  for name,ts in [('all',t),('full24-16-nomidi',full)]:
   groups.setdefault((c,m,name),[]).extend(ts)
assert cov==r['coverage'],(cov,r['coverage'])
for a in r['summary']:
 g=groups[(a['case'],a['mode'],a['group'])]; s=sorted(float(y['milliseconds']) for y in g); d=float(g[0]['deadline_ms'])
 q=lambda p:s[min(len(s)-1,math.ceil(p*len(s))-1)]
 stats={'callbacks':len(s),'mean':statistics.mean(s),'p50':q(.5),'p95':q(.95),'p99':q(.99),'p999':q(.999),'max':s[-1],'deadline':d,'p999_slack':d-q(.999),'worst_slack':d-s[-1],'misses':sum(x>d for x in s)}
 for k,v in stats.items():assert math.isclose(v,a[k],rel_tol=1.e-12,abs_tol=1.e-12),(k,v,a[k])
assert len(r['parity'])==len(r['summary'])==36
print('232 ZIP CRC; 36 PCM/raw float/input/phase hashes & prior match, all 36 traces, allocation and coverage, 36 pooled stats verified')
for m in [255,2303,3327]:
 for group in ['all','full24-16-nomidi']:
  g=[a for a in r['summary'] if a['mode']==m and a['group']==group]
  print(m,group,sum(a['callbacks'] for a in g),sum(a['misses'] for a in g))
print(cov)
