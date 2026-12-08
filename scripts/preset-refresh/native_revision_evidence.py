"""Read direct or exact-state merged checks, preserving each render's origin.

An unchanged state may retain its proof from an earlier frozen bank. A
changed state cannot borrow it; source bank and per-state hashes must match.
"""
from pathlib import Path
import copy,hashlib,json,re,zipfile

def read(path):return json.loads(path.read_text())
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def load_evidence(directory,selection,requested):
 with zipfile.ZipFile(selection) as z:entries={int(r['id'][1:]):r for r in json.loads(z.read('Bank.json'))['presets']}
 assert set(entries)==set(range(1,401))
 selected_sha=sha(selection);merged=(directory/'MERGE_STATUS.json').exists();groups={};banks=set();binaries=set()
 if merged:
  status=read(directory/'MERGE_STATUS.json');assert status['final_bank_sha256']==selected_sha
  for source in status['revisions']:
   path=Path(source['bank']);assert sha(path)==source['sha256']
   assert read(Path(source['reports'])/'INPUT.json')['bank_sha256']==source['sha256']
 else:
  inputs=read(directory/'INPUT.json');assert inputs['bank_sha256']==selected_sha and inputs['reference_velocity']==127
 for group in requested:
  rows={}
  if merged:
   counts=status['counts'][group];assert counts['checked']==counts['expected'] and counts['review']==0
   sources=[(directory/(group+'.json'),read(directory/(group+'.json')))]
  else:
   sources=[]
   for path in sorted((directory/group).glob(group+'_*.json')):
    first=int(path.stem.rsplit('_',1)[1]);proof=read(path.with_name('INPUT_'+str(first)+'.json'));assert all(proof[k]==inputs[k] for k in inputs)
    sources.append((path,read(path)))
  for path,payload in sources:
   for row in payload:
    row=copy.deepcopy(row);i=row['id'];assert i not in rows and row['name']==entries[i]['name'] and row['passed'] and not row['failures'],(group,i,row['failures'])
    m=row['metrics']
    if group!='collection-performance':assert m['key'].endswith(f'_A{i:03d}') and m['reference_velocity']==127
    if merged:assert m['native_input_sha256']==entries[i]['sha256'],'A changed payload cannot reuse an earlier render'
    else:m.update(native_input_sha256=entries[i]['sha256'],native_bank_sha256=inputs['bank_sha256'],native_report_sha256=sha(path),native_audit_binary_sha256=inputs['audit_binary_sha256'])
    for key in ('native_input_sha256','native_bank_sha256','native_report_sha256','native_audit_binary_sha256'):assert re.fullmatch('[0-9a-f]{64}',m[key])
    banks.add(m['native_bank_sha256']);binaries.add(m['native_audit_binary_sha256']);rows[i]=row
  expected={i for i,r in entries.items() if group!='collection-performance' or r['category']=='Pads'};assert set(rows)==expected,(group,len(rows),len(expected))
  groups[group]=rows
 assert len(binaries)==1,'These checks require the same audit executable'
 return dict(bank_sha256=selected_sha,reference_velocity=127,audit_binary_sha256=next(iter(binaries)),source_bank_sha256s=sorted(banks),evidence_mode='Exact-state merged frozen banks' if merged else 'Direct frozen bank'),groups
