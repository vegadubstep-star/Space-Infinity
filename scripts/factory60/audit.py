"""Run the native renderer against the exact 60 portable preset payloads."""
from pathlib import Path
import argparse,concurrent.futures,hashlib,json,os,subprocess,zipfile
from identity import engine_identity
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--groups',nargs='+',default=['max','controls-max','curation']);p.add_argument('--workers',type=int,default=2);p.add_argument('--start',type=int,default=1);p.add_argument('--end',type=int,default=61);p.add_argument('--batch',type=int,default=10);p.add_argument('--ids',nargs='+',type=int);p.add_argument('--exe',type=Path,default=ROOT/'native-vst3/build-linux/SpaceInfinitySoundAudit_artefacts/Release/SpaceInfinitySoundAudit');a=p.parse_args()
bank=ROOT/'native-vst3/Presets/Factory60/Infinity_Factory_60.zip';digest=hashlib.sha256(bank.read_bytes()).hexdigest();a.output.mkdir(parents=True,exist_ok=True)
with zipfile.ZipFile(bank) as z:manifest=json.loads(z.read('Bank.json'));assert len(manifest['presets'])==60
assert len({r['sha256'] for r in manifest['presets']})==60
identity={'bank_sha256':digest,'renderer_sha256':hashlib.sha256(a.exe.read_bytes()).hexdigest(),'resources_sha256':hashlib.sha256((ROOT/'native-vst3/Samples/Mapped/Infinity_Reference_Pack60.zip').read_bytes()).hexdigest(),'groups':a.groups}
identity.update(engine_identity());identity['source_commit']=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()
(a.output/'INPUTS.json').write_text(json.dumps(identity,indent=2)+'\n')
env={**os.environ,'DISPLAY':':102','XDG_CACHE_HOME':'/workspace/work/runtime-cache'}
def run(job):
 group,first,last=job;out=a.output/('collection-'+group);out.mkdir(exist_ok=True)
 with (out/f'{first}.log').open('w') as log:
  r=subprocess.run([str(a.exe),str(out),'collection-'+group,str(first),str(last),str(bank),'preview' if group=='max' else 'audit'],env=env,stdout=log,stderr=subprocess.STDOUT)
 return dict(group=group,first=first,last=last,returncode=r.returncode)
jobs=[(group,i,i+1) for group in a.groups for i in a.ids] if a.ids else [(group,i,min(a.end,i+a.batch)) for group in a.groups for i in range(a.start,a.end,a.batch)]
results=list(concurrent.futures.ThreadPoolExecutor(a.workers).map(run,jobs));(a.output/'JOBS.json').write_text(json.dumps(results,indent=2)+'\n')
for group in a.groups:
 rows=[]
 for path in sorted((a.output/('collection-'+group)).glob('collection-'+group+'_*.json')):rows.extend(json.loads(path.read_text()))
 rows.sort(key=lambda r:r['id']);(a.output/(group+'.json')).write_text(json.dumps(rows,indent=2)+'\n')
 expected={int(r['id'][1:]):r for r in manifest['presets']}
 assert {r['id'] for r in rows}==set(a.ids or range(a.start,a.end)),(group,'incomplete render set')
 for r in rows:assert r['metrics']['native_input_sha256']==expected[r['id']]['sha256'],(group,r['id'],'payload mismatch')
 print(group,'rows',len(rows),'failed',sum(not r['passed'] for r in rows),flush=True)
assert hashlib.sha256(bank.read_bytes()).hexdigest()==digest,'Factory bank changed during the run'
print(json.dumps(results,indent=2))
