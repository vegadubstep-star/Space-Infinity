"""Merge targeted control repairs only when each native state hash matches."""
import argparse, hashlib, json, zipfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('work',type=Path);p.add_argument('--bank',type=Path,required=True);p.add_argument('--recheck',action='append',default=[],nargs=2,type=Path);a=p.parse_args();w=a.work

def entries(path):
 with zipfile.ZipFile(path) as z:
  data={int(r['id'][1:]):r for r in json.loads(z.read('Bank.json'))['presets']}
  for row in data.values():assert hashlib.sha256(z.read(row['file'])).hexdigest()==row['sha256']
  return data
old=entries(w/'CONTROL_V1_Performance_Candidates.zip');current=entries(a.bank);rows={}
for file in sorted((w/'control-survey').glob('part-*/*.json')):
 for r in json.loads(file.read_text()):
  i=r['id'];assert i not in rows;r['metrics']['native_input_sha256']=old[i]['sha256'];rows[i]=r
for bank,file in a.recheck:
 input_rows=entries(bank)
 for r in json.loads(file.read_text()):
  i=r['id'];r['metrics']['native_input_sha256']=input_rows[i]['sha256'];rows[i]=r
assert set(rows)==set(range(1,401)),len(rows)
for i,r in rows.items():
 assert r['name']==current[i]['name'] and r['passed'] and not r['failures'],(i,r['failures'])
 assert r['metrics']['native_input_sha256']==current[i]['sha256'],(i,'changed preset has no native repair recheck')
(w/'CONTROL_FINAL_AUTHORED.json').write_text(json.dumps([rows[i] for i in sorted(rows)],indent=2)+'\n')
print('All 400 authored states have matching native payload hashes and six working performance controls.')
