"""Run hash-bound, resumable native checks on a frozen factory shortlist.

Review failures are collected rather than hidden. No shipping bank is replaced
by this command, and no existing report is treated as evidence for changed bytes.
"""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess,time
from concurrent.futures import ThreadPoolExecutor,as_completed

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def write(path,value):
 pending=path.with_suffix('.pending');pending.write_text(json.dumps(value,indent=2)+'\n');pending.replace(path)
def main():
 p=argparse.ArgumentParser();p.add_argument('work',type=Path);p.add_argument('binary',type=Path);p.add_argument('--name',default='shortlist-native-v1');p.add_argument('--groups',nargs='+',default=['collection-max','collection-controls-max','collection-performance']);p.add_argument('--workers',type=int,choices=(1,2),default=1);p.add_argument('--focus',type=Path);a=p.parse_args()
 source=a.work/'factory-shortlist';out=a.work/a.name;out.mkdir(exist_ok=True);bank=out/'Audited-Iteration.zip'
 identity=dict(bank_sha256=digest(source/'Candidates.zip'),audit_binary_sha256=digest(a.binary),reference_velocity=127,stages=a.groups)
 if a.focus:identity['focus_sha256']=digest(a.focus)
 if bank.exists():assert digest(bank)==identity['bank_sha256'],'Use a new audit name for changed state bytes'
 else:shutil.copyfile(source/'Candidates.zip',bank)
 write(out/'INPUT.json',identity);recipes=json.loads((source/'Recipes.json').read_text());write(out/'Recipes.json',recipes)
 focus=out/'PAD_FOCUS.json';write(focus,{str(i):r['name'] for i,r in enumerate(recipes,1) if r['category']=='Pads'})
 env={**os.environ,'DISPLAY':':102','XDG_CACHE_HOME':'/workspace/work/runtime-cache'};summary=[]
 def chunk(group,first,last):
  directory=out/group;directory.mkdir(exist_ok=True);report=directory/f'{group}_{first}.json';proof=directory/f'INPUT_{first}.json'
  expected={**identity,'group':group,'first':first,'last_exclusive':last}
  cached=report.exists() and proof.exists() and json.loads(proof.read_text())==expected
  if not cached:
   command=[str(a.binary.resolve()),str(directory.resolve()),group,str(first),str(last),str(bank.resolve())]
   if a.focus or group=='collection-performance':command+=['',str((a.focus or focus).resolve())]
   with (directory/f'{group}_{first}.log').open('w') as log:code=subprocess.run(command,env=env,stdout=log,stderr=subprocess.STDOUT).returncode
   if code not in (0,1) or not report.exists():raise RuntimeError(f'{group} {first}: native audit failed; inspect its log')
   write(proof,expected)
  rows=json.loads(report.read_text());return dict(group=group,first=first,cases=len(rows),passed=sum(r['passed'] for r in rows),review=[dict(id=r['id'],name=r['name'],failures=r['failures']) for r in rows if not r['passed']])
 for group in a.groups:
  ranges=[(1,401)] if a.focus or group=='collection-performance' else [(i,min(401,i+50)) for i in range(1,401,50)]
  workers=1 if group=='collection-performance' else a.workers
  write(out/'STATUS.json',dict(status='running',group=group,workers=workers,completed=summary,started_unix=time.time()))
  with ThreadPoolExecutor(max_workers=workers) as executor:
   futures=[executor.submit(chunk,group,first,last) for first,last in ranges]
   for future in as_completed(futures):
    result=future.result();summary.append(result);print(group,result['first'],result['cases'],'cases;',len(result['review']),'review',flush=True)
    write(out/'STATUS.json',dict(status='running',group=group,workers=workers,completed=summary,updated_unix=time.time()))
 write(out/'STATUS.json',dict(status='native checks complete; review and calibration still required',completed=summary,finished_unix=time.time()))
if __name__=='__main__':main()
