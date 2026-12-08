"""Install an exact, already checked selection into reproducible source assets.

No private inspiration files enter the public source tree. Per-state hashes
must survive path relocation and addition of upgrade fingerprints unchanged.
"""
from pathlib import Path
import argparse,copy,hashlib,json,shutil,sys,zipfile
from reconstruct_uploads import ROOT
sys.path.insert(0,str(ROOT/'scripts/anthem-bank'))
import build as bank

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('selection',type=Path);p.add_argument('final_native',type=Path);p.add_argument('backup',type=Path);a=p.parse_args();folder=ROOT/'native-vst3/Presets/Factory400'
 inputs=json.loads((a.final_native/'INPUT.json').read_text());assert inputs['bank_sha256']==digest(a.selection/'Candidates.zip'),'Final native render belongs to another bank'
 reports=[]
 for path in sorted((a.final_native/'collection-max').glob('collection-max_*.json')):reports+=json.loads(path.read_text())
 assert len(reports)==400 and {r['id'] for r in reports}==set(range(1,401)) and all(r['passed'] for r in reports),'Final all-preset native render must pass before source integration'
 rows=json.loads((a.selection/'Recipes.json').read_text());before=[bank.patch(r,True) for r in rows];a.backup.mkdir(exist_ok=True);previous=a.backup/'Previous_Factory_0912.zip'
 if not previous.exists():shutil.copyfile(folder/'Infinity_Factory_400.zip',previous)
 assets=[]
 for row in rows:
  for key,subdir,suffix in [('wavetable_file','Tables','.f32'),('sample_state','Instruments','.sipreset')]:
   if not row.get(key):continue
   source=ROOT/row[key];sha=digest(source)
   try:relative=source.resolve().relative_to(ROOT)
   except ValueError:
    destination=folder/subdir/('Rebuilt_'+sha[:20]+suffix);destination.parent.mkdir(exist_ok=True)
    if destination.exists():assert digest(destination)==sha
    else:shutil.copyfile(source,destination)
    relative=destination.relative_to(ROOT)
   row[key]=relative.as_posix();assets.append(dict(file=row[key],sha256=sha))
 assert before==[bank.patch(r,True) for r in rows],'Asset relocation changed a sounding state'
 (folder/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');bank.build(rows,folder/'Infinity_Factory_400.zip',factory_resources=True,previous_bank=previous)
 with zipfile.ZipFile(folder/'Infinity_Factory_400.zip') as z:manifest=json.loads(z.read('Bank.json'))
 expected={f'A{i:03d}':hashlib.sha256(data).hexdigest() for i,data in enumerate(before,1)}
 assert all(expected[r['id']]==r['sha256'] for r in manifest['presets'])
 catalogue=json.loads((folder/'Catalogue.json').read_text());catalogue.update(active_presets=400,categories={cat:sum(r['category']==cat for r in rows) for cat in ('Bass','Leads','Plucks','Pads','Stabs','Instruments','Arps')},bank_sha256=digest(folder/'Infinity_Factory_400.zip'),minimum_version=manifest['minimum_version'],presets=[{k:r[k] for k in ('id','name','category','sha256')} for r in manifest['presets']],sound_quality_revision=1)
 (folder/'Catalogue.json').write_text(json.dumps(catalogue,indent=2)+'\n')
 (a.backup/'SOURCE_INTEGRATION.json').write_text(json.dumps(dict(shipping_bank_sha256=catalogue['bank_sha256'],native_input_bank_sha256=inputs['bank_sha256'],state_payloads_identical=True,assets=assets,previous_bank_sha256=digest(previous),note='Only resource paths and manifest upgrade fingerprints differ; all 400 sound-state bytes match the final native input.'),indent=2)+'\n')
 print('Integrated 400 exact native-checked payloads, source assets and upgrade fingerprints')
if __name__=='__main__':main()
