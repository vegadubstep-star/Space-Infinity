"""Screen the revised pad voices without ambience or unequal amp contours."""
from pathlib import Path
import argparse,json,hashlib
import numpy as np

def main():
 p=argparse.ArgumentParser();p.add_argument('native',type=Path);p.add_argument('output',type=Path);a=p.parse_args();inputs=json.loads((a.native/'INPUT.json').read_text());assert inputs['bank_sha256']==hashlib.sha256((a.native/'Audited-Iteration.zip').read_bytes()).hexdigest()
 rows=json.loads((a.native/'collection-curation/collection-curation_1.json').read_text());assert len(rows)==60 and all(r['passed'] and not r['failures'] for r in rows)
 def vectors(scene,field):
  x=np.asarray([r['metrics'][scene][field] for r in rows]);return x/np.maximum(1e-30,np.linalg.norm(x,axis=1))[:,None]
 sims={s:vectors(s,'spectrum')@vectors(s,'spectrum').T for s in ('dry','body','bright')};x=vectors('dry','envelope');env=x@x.T;score=.4*sims['dry']+.25*sims['body']+.35*sims['bright'];pairs=[]
 for i,r in enumerate(rows):
  for j in range(i):
   if score[i,j]>.985 and min(sims['dry'][i,j],sims['body'][i,j])>.98 and sims['bright'][i,j]>.99 and env[i,j]>.995:
    pairs.append(dict(ids=[rows[j]['id'],r['id']],names=[rows[j]['name'],r['name']],weighted_spectral=float(score[i,j]),dry=float(sims['dry'][i,j]),body=float(sims['body'][i,j]),bright=float(sims['bright'][i,j]),envelope=float(env[i,j])))
 result=dict(bank_sha256=inputs['bank_sha256'],native_report_sha256=hashlib.sha256((a.native/'collection-curation/collection-curation_1.json').read_bytes()).hexdigest(),pad_voices=60,review_candidates=pairs,scope='Matched fundamental, dry/body/bright core voices. Numerical screening does not prove human perceptual uniqueness.')
 a.output.write_text(json.dumps(result,indent=2)+'\n');print('Revised pad core screen:',len(pairs),'review candidates')
 if pairs:raise SystemExit(1)
if __name__=='__main__':main()
