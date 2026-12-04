"""Render a fresh installed factory bank; resume completed rows after interruption."""
import argparse,json,subprocess,time
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('output',type=Path);parser.add_argument('--workers',type=int,default=4);parser.add_argument('--resume',action='store_true');args=parser.parse_args();assert 1<=args.workers<=16
root=Path(__file__).resolve().parents[2];output=args.output.resolve();output.mkdir(parents=True,exist_ok=True)
exe=root/'native-vst3/build-linux/SpaceInfinityReview_artefacts/Release/SpaceInfinityReview';wrapper=Path('/tmp/run-infinity-checks.py');runtime=output/'RuntimeLibrary'
def command(folder,first,last):return ['python',str(wrapper),str(exe),str(folder),str(root),'-',str(first),str(last),str(runtime),'-','--macro-scenes']
if not args.resume:
 assert not list(output.glob('part-*/Measurements.json')),'Use a fresh output directory or --resume'
 with (output/'bootstrap.log').open('w') as log:subprocess.run(command(output/'bootstrap',1,1),cwd=root,stdout=log,stderr=subprocess.STDOUT,check=True)
else:assert runtime.is_dir(),'No installed runtime to resume'
(output/'.complete').unlink(missing_ok=True);jobs=[]
for i in range(args.workers):
 first=1+300*i//args.workers;last=1+300*(i+1)//args.workers;folder=output/f'part-{i+1:02d}';folder.mkdir(exist_ok=True);prefix=[]
 if args.resume and (folder/'Measurements.json').exists():
  doc=json.loads((folder/'Measurements.json').read_text());assert doc['version']=='0.9.8';prefix=doc['presets'];first+=len(prefix);assert first<=last
 if first==last:continue
 target=folder/f'resume-{first}-{time.time_ns()}' if args.resume else folder;target.mkdir(exist_ok=True);log=(target/'render.log').open('w');process=subprocess.Popen(command(target,first,last),cwd=root,stdout=log,stderr=subprocess.STDOUT);jobs.append((process,log,folder,target,prefix));print(f'Started {folder.name}: bank rows {first}–{last-1}; retained {len(prefix)} completed rows',flush=True)
(output/'Jobs.json').write_text(json.dumps({'processes':[p.pid for p,*_ in jobs]}))
def collect(job,strict=False):
 p,log,folder,target,prefix=job
 if target==folder:return
 try:doc=json.loads((target/'Measurements.json').read_text())
 except (FileNotFoundError,json.JSONDecodeError):
  if strict:raise
  return
 doc['presets']=prefix+doc['presets'];assert len({r['key'] for r in doc['presets']})==len(doc['presets'])
 temporary=folder/'Measurements.next';temporary.write_text(json.dumps(doc));temporary.replace(folder/'Measurements.json')
while any(p.poll() is None for p,*_ in jobs):
 time.sleep(5)
 for job in jobs:
  p=job[0];collect(job)
  if p.poll() not in (None,0):
   for other,*_ in jobs:
    if other.poll() is None:other.terminate()
   raise SystemExit(f'{job[2].name} failed; inspect its render.log')
for job in jobs:
 p,log,folder,*_=job;collect(job,True);log.close();assert p.returncode==0;print(f'Completed {folder.name}: exit {p.returncode}',flush=True)
rows=[]
for path in output.glob('part-*/Measurements.json'):rows+=json.loads(path.read_text())['presets']
assert len(rows)==len({r['key'] for r in rows})==300
(output/'.complete').write_text('300 presets; 1200 measured scenes\n')
