"""Compare matching measured pad workloads; do not call them DAW percentages."""
from pathlib import Path
import argparse,hashlib,json,statistics

def read(folder):
 inputs=json.loads((folder/'INPUT.json').read_text());assert inputs['bank_sha256']==hashlib.sha256((folder/'Audited-Iteration.zip').read_bytes()).hexdigest()
 report=folder/'collection-performance/collection-performance_1.json';rows=json.loads(report.read_text());assert len(rows)==60 and all(r['passed'] for r in rows)
 return inputs,{r['id']:r for r in rows},hashlib.sha256(report.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('before',type=Path);p.add_argument('after',type=Path);p.add_argument('output',type=Path);a=p.parse_args();bi,b,bsha=read(a.before);ai,c,asha=read(a.after);assert set(b)==set(c) and bi['audit_binary_sha256']==ai['audit_binary_sha256'];rows=[]
 for i,x in b.items():
  y=c[i];assert x['name']==y['name'];before=x['metrics']['cpu_ratio'];after=y['metrics']['cpu_ratio'];rows.append(dict(id=i,name=x['name'],before_cpu_ratio=before,after_cpu_ratio=after,reduction=1-after/before))
 report=dict(presets=rows,count=60,core_oversampling_retained=4,before_bank_sha256=bi['bank_sha256'],after_bank_sha256=ai['bank_sha256'],before_report_sha256=bsha,after_report_sha256=asha,audit_binary_sha256=bi['audit_binary_sha256'],median_before=statistics.median(r['before_cpu_ratio'] for r in rows),median_after=statistics.median(r['after_cpu_ratio'] for r in rows),maximum_before=max(r['before_cpu_ratio'] for r in rows),maximum_after=max(r['after_cpu_ratio'] for r in rows),scope='First 0.9.13 shortlist versus revised preset budget on the same native machine/executable, 20 overlapping four-note chords at velocity100, 48kHz/128frames, no competing local audio/compile job. Filters and engine quality retained; preset unison counts and VCA release changed. Native elapsed-work ratios, not FL Studio percentages or a claim of identical audio.')
 a.output.write_text(json.dumps(report,indent=2)+'\n');print('Pad budget median:',report['median_before'],'->',report['median_after'],'maximum:',report['maximum_before'],'->',report['maximum_after'])
if __name__=='__main__':main()
