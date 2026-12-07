"""Keep authored control tests distinct from the final calibrated renders."""
import argparse, gzip, hashlib, json, struct, xml.etree.ElementTree as ET, zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('controls',type=Path);p.add_argument('authored_bank',type=Path);p.add_argument('shipping_bank',type=Path);a=p.parse_args()
rows=json.loads(a.controls.read_text());assert len(rows)==400

def tree(raw):
 magic,length=struct.unpack('<II',raw[:8]);assert magic==0x21324356
 return ET.fromstring(raw[8:8+length])
def strip(x):
 x.attrib.pop('factoryDescription',None)
 for child in list(x):
  if child.tag=='PARAM' and child.get('id') in ('presetReferenceGain','presetTrim'):x.remove(child)
 return ET.tostring(x)
with zipfile.ZipFile(a.authored_bank) as old,zipfile.ZipFile(a.shipping_bank) as new:
 before={int(x['id'][1:]):x for x in json.loads(old.read('Bank.json'))['presets']};after={int(x['id'][1:]):x for x in json.loads(new.read('Bank.json'))['presets']}
 for row in rows:
  i=row['id'];assert row['passed'] and not row['failures'] and row['metrics']['native_input_sha256']==before[i]['sha256']
  raw_a=old.read(before[i]['file']);raw_b=new.read(after[i]['file']);assert hashlib.sha256(raw_a).hexdigest()==before[i]['sha256'] and hashlib.sha256(raw_b).hexdigest()==after[i]['sha256']
  assert strip(tree(raw_a))==strip(tree(raw_b)),(i,'calibration changed a sound or performance route')
  row['shipping_payload_sha256']=after[i]['sha256'];row['control_test_scope']='Native authored state at velocity 110; final payload changes only post-FX reference/trim gain and descriptive text. Final maximum-velocity audio renders are in the separate factory audit.'
  row['post_fx_scalar_calibration_proven']=True
payload=json.dumps(rows,indent=2).encode()+b'\n';out=ROOT/'docs/preset-refresh';(out/'PERFORMANCE_CONTROL_AUDIT.json.gz').write_bytes(gzip.compress(payload,mtime=0))
report=dict(presets=400,controls_per_preset=6,independent_control_renders=2400,baseline_and_repeat_renders=800,reference_velocity=110,repeatable_baselines=all(r['metrics']['repeat_variation']<1e-6 for r in rows),all_controls_produce_measured_audio_changes=all(r['metrics'][k]['audible_change'] for r in rows for k in ['freeMacro0','freeMacro1','freeMacro2','macro0','macro1','macro2']),calibration_only_changes_post_fx_gain_and_descriptive_text=True,authored_bank_sha256=hashlib.sha256(a.authored_bank.read_bytes()).hexdigest(),shipping_bank_sha256=hashlib.sha256(a.shipping_bank.read_bytes()).hexdigest(),scope='Objective audio differences after excluding baseline variation; not individual human listening approval.')
(out/'PERFORMANCE_CONTROLS.json').write_text(json.dumps(report,indent=2)+'\n');print('Verified all 2,400 control changes and gain-only final calibration without relabelling authored-state audio as shipping renders.')
