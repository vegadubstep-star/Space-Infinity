"""Merge native stages by stable ID and verify every shipped state was tested.

Pass ordered --bank/--report pairs; later rechecks replace earlier measurements.
The bank hash proves the precise state bytes imported by that native run.
"""
import argparse,json,zipfile
from pathlib import Path
def merge(shipping,banks,reports):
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
 for i,row in combined.items():assert row['metrics']['native_input_sha256']==entries[i]['sha256'],('Shipping state changed without native recheck',i,row['name'])
 return [combined[i] for i in sorted(combined)]
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('shipping',type=Path);p.add_argument('--bank',type=Path,action='append',required=True);p.add_argument('--report',type=Path,action='append',required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();assert len(a.bank)==len(a.report)
 rows=merge(a.shipping,a.bank,a.report);a.output.write_text(json.dumps(rows,indent=2)+'\n');print('All 400 exact shipping payloads have native render evidence.')
