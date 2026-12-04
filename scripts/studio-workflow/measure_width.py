"""Recheck factory patches whose active single-voice Width path changed.
Use the baseline render's actual parameter snapshots, retaining the normal
four-scene native measurement protocol. This does not edit a user library.
"""
import argparse,json,os,signal,subprocess
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument('baseline',type=Path);parser.add_argument('output',type=Path);parser.add_argument('runtime',type=Path)
a=parser.parse_args();root=Path(__file__).resolve().parents[2];a.output=a.output.resolve();a.output.mkdir(parents=True,exist_ok=True)
rows=sum([json.loads(p.read_text())['presets'] for p in sorted(a.baseline.glob('part-*/Measurements.json'))],[])
assert len(rows)==300
changed=[]
for row in rows:
 s=row['settings'];affected=[]
 for i in (1,2):
  active=s.get(f'osc{i}Enabled',1)>0 and (s.get('source',0)==0 or (i==2 and s.get('sampleOscEnabled',0)>.5))
  if active and s.get(f'osc{i}Unison')==1 and s.get(f'osc{i}Width',0)>0 and (s.get('manualUnison',0)<.5 or s.get(f'osc{i}Stack',0)==0):affected.append(i)
 if affected:changed.append({'key':row['key'],'name':row['name'],'oscillators':affected})
assert changed
(a.output/'Affected.json').write_text(json.dumps(changed,indent=2)+'\n')
selection=a.output/'Selection.json';selection.write_text(json.dumps({r['key']:{} for r in changed}))
exe=root/'native-vst3/build-linux/SpaceInfinityReview_artefacts/Release/SpaceInfinityReview'
jobs=[]
for part,first,last in [(1,1,151),(2,151,301)]:
 folder=a.output/f'part-{part:02d}';folder.mkdir(exist_ok=True);log=(folder/'render.log').open('w')
 cmd=['python','/tmp/run-infinity-checks.py',str(exe),str(folder),str(root),str(selection),str(first),str(last),str(a.runtime.resolve()),'--changed-only','--macro-scenes']
 jobs.append((subprocess.Popen(cmd,cwd=root,stdout=log,stderr=subprocess.STDOUT,start_new_session=True),log,folder))
 print(f'Started {folder.name}',flush=True)
try:
 for process,log,folder in jobs:
  result=process.wait();log.close();assert result==0,f'{folder} failed'
finally:
 for process,log,folder in jobs:
  if process.poll() is None:
   os.killpg(process.pid,signal.SIGTERM);process.wait()
  if not log.closed:log.close()
actual=sum([json.loads(p.read_text())['presets'] for p in a.output.glob('part-*/Measurements.json')],[])
assert {r['key'] for r in actual}=={r['key'] for r in changed}
(a.output/'.complete').write_text(f'{len(actual)} affected factory defaults; {len(actual)*4} scenes\n')
print(f'Completed {len(actual)} affected factory presets / {len(actual)*4} scenes',flush=True)
