"""Merge native checks across exact frozen preset-state revisions.

A retained voice may reuse its check only when the final payload bytes are
identical. All replacements and route changes need their own native check.
"""
from pathlib import Path
import argparse,copy,hashlib,json,zipfile

def entries(bank):
 with zipfile.ZipFile(bank) as z:return {int(r['id'][1:]):r for r in json.loads(z.read('Bank.json'))['presets']}
def main():
 p=argparse.ArgumentParser();p.add_argument('bank',type=Path);p.add_argument('--revision',nargs=2,action='append',metavar=('BANK','REPORT_DIRECTORY'),required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--groups',nargs='+',choices=('collection-max','collection-controls-max','collection-performance'),default=('collection-max','collection-controls-max','collection-performance'));a=p.parse_args();final=entries(a.bank);available={g:{} for g in a.groups};proof=[]
 for bank_path,directory in a.revision:
  bank=Path(bank_path);directory=Path(directory);manifest=entries(bank);sha=hashlib.sha256(bank.read_bytes()).hexdigest();inputs=json.loads((directory/'INPUT.json').read_text());assert inputs['bank_sha256']==sha,(bank,'stale native input')
  for group in available:
   reports=sorted(directory.glob(f'**/{group}_*.json'))
   for report in reports:
    for row in json.loads(report.read_text()):
     i=row['id'];entry=manifest[i];assert row['name']==entry['name']
     if group!='collection-performance':assert row['metrics']['key'].endswith(f'_A{i:03d}')
     if final[i]['sha256']!=entry['sha256']:continue
     current=copy.deepcopy(row);current['metrics']['native_input_sha256']=entry['sha256'];current['metrics']['native_bank_sha256']=sha;current['metrics']['native_report_sha256']=hashlib.sha256(report.read_bytes()).hexdigest();current['metrics']['native_audit_binary_sha256']=inputs['audit_binary_sha256'];available[group][i]=current
  proof.append(dict(bank=str(bank),sha256=sha,reports=str(directory)))
 a.output.mkdir(exist_ok=True);missing={};counts={}
 for group,rows in available.items():
  expected={i for i,r in final.items() if group!='collection-performance' or r['category']=='Pads'};missing[group]=sorted(expected-set(rows));counts[group]=dict(expected=len(expected),checked=len(rows),review=sum(not r['passed'] for r in rows.values()))
  (a.output/(group+'.json')).write_text(json.dumps([rows[i] for i in sorted(rows)],indent=2)+'\n')
 status=dict(final_bank_sha256=hashlib.sha256(a.bank.read_bytes()).hexdigest(),counts=counts,missing=missing,revisions=proof,complete=all(not ids for ids in missing.values()))
 (a.output/'MERGE_STATUS.json').write_text(json.dumps(status,indent=2)+'\n');print(json.dumps(counts));print('Missing:',{g:len(v) for g,v in missing.items()})
if __name__=='__main__':main()
