import csv,hashlib,json,math,pathlib,statistics,sys,wave,zipfile
import numpy as np
z,p,prior=map(pathlib.Path,sys.argv[1:4])
assert z.stat().st_size==111833079 and hashlib.sha256(z.read_bytes()).hexdigest()=="4a44b531e9958741e92398a2b87da74c4dc7b493c2a5629b7bcea1be8cd64f21"
with zipfile.ZipFile(z) as a:assert len(a.namelist())==270 and a.testzip() is None
r=json.loads((p/'report.json').read_text());old=json.loads(prior.read_text())
groups={}; records={};cov={m:{k:0 for k in v} for m,v in r['coverage'].items()}
for x in r['parity']:
 i,c,m=x['pass'],x['case'],x['mode'];f=p/f'pass{i}-mode{m}'
 with wave.open(str(f/f'pad-{c}.wav'),'rb') as w:
  assert [w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]==x['format']
  assert hashlib.sha256(w.readframes(w.getnframes())).hexdigest()==x['pcm']
 raw=(f/f'pad-{c}-host.f32').read_bytes()
 assert len(raw)==x['format'][1]*x['format'][3]*4
 assert hashlib.sha256(raw).hexdigest()==x['float']==(f/f'pad-{c}-float-sha.txt').read_text().strip()
 assert np.isfinite(np.frombuffer(raw,dtype='<f4')).all()
 assert (f/f'pad-{c}-input.txt').read_text()==x['input']
 assert (f/f'pad-{c}-phase-control-hash.txt').read_text().strip()==x['phase_control']
 b=next(y for y in old['parity'] if y['case']==c and y['mode']==255 and not y['count'])
 assert all(x[k]==b[k] for k in ('format','input'))
 assert x['exact_4x']==all(x[k]==b[k] for k in ('pcm','float'))
 if m!=1023:assert x['exact_4x']
 q=next(y for y in r['parity'] if y['case']==c and y['mode']==m)
 assert all(x[k]==q[k] for k in ('format','pcm','float','input','phase_control'))
 assert x['phase_control']==next(y for y in r['parity'] if y['case']==c)['phase_control']
 t=list(csv.DictReader((f/f'pad-{c}-trace.csv').open()))
 a=next(y for y in csv.DictReader((f/'summary.csv').open()) if int(y['case'])==c)
 assert [int(y['index']) for y in t]==list(range(len(t))) and len(t)==int(a['callbacks'])
 assert max(int(y['active']) for y in t)==int(a['peak_active'])==24
 assert max(int(y['released']) for y in t)==int(a['peak_released'])==24
 assert all(int(a[k])==0 for k in ('new_calls','new_bytes','delete_calls','worker_new','worker_bytes','worker_delete','packet_restarts','tile_invariant_failures'))
 full=[y for y in t if int(y['active'])==24 and int(y['released'])==16 and int(y['midi_events'])==0]
 assert len(full)==int(a['full_no_midi'])
 for g,key in ((t,'misses'),(full,'full_misses')):assert int(a[key])==sum(float(y['milliseconds'])>float(y['deadline_ms']) for y in g)
 assert int(a['source_full_samples'])==int(a['source_evaluated'])+int(a['source_interpolated'])
 if x['count']:
  for k in cov[str(m)]:cov[str(m)][k]+=int(a[k])
 else:
  for name,g in [('all',t),('full24-16-nomidi',full)]:groups.setdefault((c,m,name),[]).extend(g)
 records[i,c]=a
assert len(records)==42 and cov==r['coverage']
for a in r['summary']:
 g=groups[a['case'],a['mode'],a['group']];s=sorted(float(y['milliseconds']) for y in g);d=float(g[0]['deadline_ms']);q=lambda f:s[math.ceil(f*len(s))-1]
 check={'callbacks':len(s),'mean':statistics.mean(s),'p50':q(.5),'p95':q(.95),'p99':q(.99),'p999':q(.999),'max':s[-1],'deadline':d,'p999_slack':d-q(.999),'worst_slack':d-s[-1],'misses':sum(v>d for v in s)}
 assert all(math.isclose(v,a[k],abs_tol=1e-12,rel_tol=1e-12) for k,v in check.items())
assert len(r['summary'])==36
for a in r['quality']:
 c=a['case'];x=np.fromfile(p/'pass1-mode255'/f'pad-{c}-host.f32',dtype='<f4').astype(np.float64).reshape(-1,2);y=np.fromfile(p/'pass2-mode1023'/f'pad-{c}-host.f32',dtype='<f4').astype(np.float64).reshape(-1,2)
 e=y-x;db=lambda v:10*math.log10(max(1.e-300,v));corr=lambda v:float(np.dot(v[:,0],v[:,1])/max(1.e-300,np.linalg.norm(v[:,0])*np.linalg.norm(v[:,1])))
 check={'host_relative_db':db(np.sum(e**2)/max(1.e-300,np.sum(x**2))),'host_max_abs':np.max(np.abs(e)),'rms_delta_db':db(np.mean(y**2))-db(np.mean(x**2)),'mono_rms_delta_db':db(np.mean(y.mean(axis=1)**2))-db(np.mean(x.mean(axis=1)**2)),'correlation_delta':corr(y)-corr(x),'peak_delta':np.max(np.abs(y))-np.max(np.abs(x)),'max_step_delta':np.max(np.abs(np.diff(y,axis=0)))-np.max(np.abs(np.diff(x,axis=0)))}
 assert all(math.isclose(v,a[k],rel_tol=1e-8,abs_tol=1e-9) for k,v in check.items()),(c,check)
 if a['source_interpolated']:
  s=records[5,c];assert math.isclose(a['source_skip_rel_db'],db(float(s['source_error_power'])/float(s['source_ref_power'])),rel_tol=1e-12);assert a['source_skip_max_abs']==float(s['source_max_error'])
  assert not a['research_screen']
 else:assert np.array_equal(x,y)
print('270 CRC, 42 native WAV PCM and raw-float hashes, identities, repeat/control parity, 42 actual trace/count rows, 36 pooled summaries, 6 host quality rows independently verified')
for m in (255,511,1023):
 for n in ('all','full24-16-nomidi'):
  a=[v for v in r['summary'] if v['mode']==m and v['group']==n];print(m,n,sum(v['callbacks'] for v in a),sum(v['misses'] for v in a))
print(cov)
