"""Only new 26 states need repeat renders; prior exact nonpad states retain actual native evidence."""
from pathlib import Path
import argparse, hashlib,json,zipfile,re
p=argparse.ArgumentParser();p.add_argument('phase',choices=['focus','merge']);p.add_argument('--dir',type=Path,default=Path('release/pad-audit'));a=p.parse_args()
P=a.dir;previous=Path('release/round2/pad-audit/collection-premium-dry_1.json')
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
with zipfile.ZipFile(P/'Space-Infinity-Factory-Batch.zip') as z:
 m=json.loads(z.read('Bank.json'));bank={x['name']:x for x in m['presets']};assert len(bank)==119
 for r in bank.values():assert hashlib.sha256(z.read(r['file'])).hexdigest()==r['sha256']
old=read(previous);assert len(old)==119 and len({r['name'] for r in old})==119 and all(r['passed'] and not r['failures'] for r in old)
same={r['name']:r for r in old if bank[r['name']]['category']!='Pads'}
padnames={n for n,r in bank.items() if r['category']=='Pads'}
assert len(padnames)==26 and len(same)==93
assert all(r['metrics']['native_input_sha256']==bank[n]['sha256'] for n,r in same.items())
focus={str(r['id']):True for r in old if r['name'] in padnames};assert len(focus)==26
if a.phase=='focus':
 (P/'PAD_FOCUS.json').write_text(json.dumps(focus,indent=2));print('Exact 26-state native audit focus created; verified 93 unchanged native inputs')
else:
 f=P/'focus-pass'/'collection-premium-dry_1.json';fresh=read(f);assert len(fresh)==26 and {r['name'] for r in fresh}==padnames
 for r in fresh:
  x=r['metrics'];assert r['passed'] and not r['failures'],(r['name'],r['failures'])
  assert x['native_input_sha256']==bank[r['name']]['sha256'] and x['core_clean_direct_gin'] is True and x['signature_strength']==0 and x['engine_mode']==0 and x['source']==0
 fresh={r['name']:r for r in fresh}
 result=[(same if r['name'] in same else fresh)[r['name']] for r in old]
 assert len(result)==119 and all(r['metrics']['native_input_sha256']==bank[r['name']]['sha256'] for r in result)
 (P/'collection-premium-dry_1.json').write_text(json.dumps(result,indent=2)+'\n')
 proof={'reused_native_states':93,'fresh_native_states':26,'prior_run':52009987442,'prior_commit':'9008958914de970aba68e9721d8379c33072af1c','prior_report_sha256':hashlib.sha256(previous.read_bytes()).hexdigest(),'fresh_report_sha256':hashlib.sha256(f.read_bytes()).hexdigest(),'nonpad_states':[{ 'name':n,'native_input_sha256':r['metrics']['native_input_sha256']} for n,r in same.items()]}
 (P/'REUSED_NONPAD_AUDIT.json').write_text(json.dumps(proof,indent=2)+'\n')
 logs=(P/'PAD_NATIVE_AUDIO.txt').read_text(encoding='utf-8-sig')
 (P/'ALL_119_AUDIO.txt').write_text('26 fresh native audio audits + 93 verified byte-identical non-pad native results from run 52009987442; same production DSP. The 93 reused results are individually pinned by their actual native input SHA256.\n'+logs,encoding='utf-8')
 print('Verified 26 fresh + 93 prior byte-identical actual native audits; 119 total.')
