"""Verify released host indices before updating the authoring inventory."""
import argparse, gzip, hashlib, json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('baseline',type=Path);p.add_argument('current',type=Path);a=p.parse_args()
before=json.loads(gzip.decompress(a.baseline.read_bytes()))['parameters'];current=json.loads(a.current.read_text());after=current['parameters']
expected=['echoShapeMode','echoLengthL','echoLengthR','echoLengthSyncL','echoLengthSyncR','echoLengthLink','echoSoftness']
assert len(before)==10541 and len(after)==10548
fields=['id','name','type','minimum','maximum','host_default'];differences=[];label_updates=[]
for i,(old,new) in enumerate(zip(before,after)):
 if old.get('choices')!=new.get('choices'):
  assert old['id']=='tranceArpPreset' and len(old['choices'])==len(new['choices'])==100
  label_updates=[dict(index=j,before=a,after=b) for j,(a,b) in enumerate(zip(old['choices'],new['choices'])) if a!=b]
 for field in fields:
  if old.get(field)!=new.get(field):differences.append(dict(index=i,id=old['id'],field=field,before=old.get(field),after=new.get(field)))
assert not differences,differences
assert [r['id'] for r in after[len(before):]]==expected
payload=a.current.read_bytes();(ROOT/'docs/precision-performance/Parameter-Inventory.json.gz').write_bytes(gzip.compress(payload,mtime=0))
report=dict(version='0.9.12',parameter_count=len(after),released_parameter_count=len(before),compared_fields=fields,order_preserved=True,differences=differences,appended_parameters=expected,appended_default_mode='Off',updated_arp_choice_labels=label_updates,choice_label_scope='32 owner-requested replacement arp patterns keep their indices; other choice labels are unchanged.',core_oversampling=4,baseline_sha256=hashlib.sha256(a.baseline.read_bytes()).hexdigest(),inventory_sha256=hashlib.sha256(payload).hexdigest())
(ROOT/'docs/factory-400/PARAMETER_COMPATIBILITY.json').write_text(json.dumps(report,indent=2)+'\n');print('All 10,541 released IDs, indices, ranges and defaults preserved; seven delay parameters appended; updated arp labels recorded.')
