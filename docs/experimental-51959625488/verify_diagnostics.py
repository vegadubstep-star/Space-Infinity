"""Independent check of original failed run diagnostic artifact and verified old bank."""
import csv,hashlib,io,json,math,statistics,sys,wave,zipfile
from pathlib import Path
d=Path(sys.argv[1]);b=Path(sys.argv[2])
assert d.stat().st_size==35863305
assert hashlib.sha256(d.read_bytes()).hexdigest()=='6d3fd76100fe99359c864f9f5972c18db32993003749172c5be71455528126e7'
assert hashlib.sha256(b.read_bytes()).hexdigest()=='79d599c6abc0299d5202b409f4b80d8f14cbca1dba5848c2020dea8a745c5067'
base='release/native-edge-quality/pad-frame-bank/'
with zipfile.ZipFile(d) as z,zipfile.ZipFile(b) as old:
 assert z.testzip() is None and len(z.namelist())==138 and old.testzip() is None
 r=json.loads(z.read(base+'report.json')); rows=list(csv.DictReader(z.read(base+'pass-summary.csv').decode().splitlines()))
 assert len(rows)==30 and len(r['parity'])==30 and len(r['prior_comparisons'])==30
 assert all(x['exact'] for x in r['parity']+r['prior_comparisons'])
 traces={}
 for v in r['parity']:
  folder=base+f"pass{v['pass']}-mode{v['mode']}/"
  prefix=folder+f"pad-{v['case']}"
  with wave.open(io.BytesIO(z.read(prefix+'.wav'))) as w:
   assert [w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]==v['format']
   assert hashlib.sha256(w.readframes(w.getnframes())).hexdigest()==v['pcm']
  assert z.read(prefix+'-float-sha.txt').decode().strip()==v['float']
  assert z.read(prefix+'-input.txt').decode().replace('\r\n','\n')==v['input']
  tr=list(csv.DictReader(z.read(prefix+'-trace.csv').decode().splitlines())); t=[float(x['milliseconds']) for x in tr]
  assert [int(x['index']) for x in tr]==list(range(len(tr)))
  row=next(x for x in rows if int(x['pass'])==v['pass'] and int(x['case'])==v['case'])
  deadline=float(row['deadline']);full=[float(x['milliseconds']) for x in tr if int(x['active'])==24 and int(x['released'])==16 and int(x['midi_events'])==0]
  assert len(t)==int(row['callbacks']) and len(full)==int(row['full_no_midi'])
  assert sum(x>deadline for x in t)==int(row['misses']) and sum(x>deadline for x in full)==int(row['full_misses'])
  assert all(int(row[k])==0 for k in ('new_calls','new_bytes','delete_calls'))
  traces[v['pass'],v['case']]=(t,full)
 assert len(r['summary'])==24
 for s in r['summary']:
  p=(0,3) if s['mode']==3 else (1,2)
  times=sorted(sum([traces[i,s['case']][s['group']=='full24-16-nomidi'] for i in p],[]))
  assert len(times)==s['callbacks'] and sum(x>s['deadline'] for x in times)==s['misses']
  assert math.isclose(statistics.mean(times),s['mean'],abs_tol=1e-10)
  for q,quant in [('p50',.5),('p95',.95),('p99',.99),('p999',.999),('max',1)]:
   # nearest rank, match native report
   assert math.isclose(times[max(0,math.ceil(len(times)*quant)-1)],s[q],abs_tol=1e-10),(s,q)
 h={x['name']:x['sha256'] for x in json.loads(old.read('Bank.json'))['presets']}
 f=json.loads(z.read('release/audit/collection-premium-dry_1.json').decode('utf-8-sig'))
 assert len(f)==119 and all(x['passed'] and h[x['name']]==x['metrics']['native_input_sha256'] for x in f)
 print('30 PCM hashes, recorded host float hashes, exact inputs, raw traces, summary statistics, allocation counts and 119 old-release factory-state hashes verified.')
