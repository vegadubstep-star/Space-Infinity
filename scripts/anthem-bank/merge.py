"""Merge native stages by stable ID and verify every shipped state was tested.

Pass ordered --bank/--report pairs; later rechecks replace earlier measurements.
The bank hash proves the precise state bytes imported by that native run.
"""
import argparse,json,struct,zipfile,xml.etree.ElementTree as ET
from pathlib import Path
def merge(shipping,banks,reports,cosmetic_before=None):
 combined={}
 for bank,report in zip(banks,reports):
  with zipfile.ZipFile(bank) as z:manifest=json.loads(z.read('Bank.json'))
  entries={int(r['id'][1:]):r for r in manifest['presets']}
  for row in json.loads(report.read_text()):
   i=row['id'];assert i in entries and row['metrics']['key'].endswith(f'_A{i:03d}')
   assert row['name']==entries[i]['name']
   row['metrics']['native_input_sha256']=entries[i]['sha256'];combined[i]=row
 with zipfile.ZipFile(shipping) as z:entries={int(r['id'][1:]):r for r in json.loads(z.read('Bank.json'))['presets']}
 assert set(combined)==set(entries)==set(range(1,401))
 if cosmetic_before:
  with zipfile.ZipFile(cosmetic_before) as old,zipfile.ZipFile(shipping) as new:
   previous={int(r['id'][1:]):r for r in json.loads(old.read('Bank.json'))['presets']}
   assert set(previous)==set(entries)
   for i,row in combined.items():
    before=previous[i];after=entries[i]
    assert row['metrics']['native_input_sha256']==before['sha256']
    if before['sha256']==after['sha256']:continue
    def tree(data):
     magic,length=struct.unpack('<II',data[:8]);assert magic==0x21324356
     return ET.fromstring(data[8:8+length])
    a=tree(old.read(before['file']));b=tree(new.read(after['file']))
    assert a.get('presetDisplayName')==before['name'] and b.get('presetDisplayName')==after['name']
    a.attrib.pop('presetDisplayName');b.attrib.pop('presetDisplayName')
    assert ET.tostring(a)==ET.tostring(b),('A cosmetic rename changed sound settings',i)
    row['native_render_name']=row['name'];row['name']=after['name']
    row['metrics']['shipping_payload_sha256']=after['sha256']
    row['metrics']['cosmetic_rename_verified']='Only presetDisplayName changed; every sound-setting and route is identical to the native-rendered state.'
 for i,row in combined.items():assert row['metrics'].get('shipping_payload_sha256',row['metrics']['native_input_sha256'])==entries[i]['sha256'],('Shipping state changed without native recheck',i,row['name'])
 return [combined[i] for i in sorted(combined)]
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('shipping',type=Path);p.add_argument('--bank',type=Path,action='append',required=True);p.add_argument('--report',type=Path,action='append',required=True);p.add_argument('--cosmetic-bank-before',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();assert len(a.bank)==len(a.report)
 rows=merge(a.shipping,a.bank,a.report,a.cosmetic_bank_before);a.output.write_text(json.dumps(rows,indent=2)+'\n');print('All 400 shipping states have native evidence; any cosmetic renames preserve the complete sound state.')
