"""Calibrate the role-aware performance mappings from real native renders.

The independent-control scenes use velocity 110. Reserve another 2 dB on
those peaks before the final maximum-velocity shipping-state checks.
"""
import argparse, copy, importlib.util, json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('bank_review',ROOT/'scripts/anthem-bank/review.py');review=importlib.util.module_from_spec(spec);spec.loader.exec_module(review)
p=argparse.ArgumentParser();p.add_argument('work',type=Path);a=p.parse_args();w=a.work
recipes=json.loads((w/'PERFORMANCE_AUTHORED_FINAL.json').read_text())
raw=review.read_reports(sorted((w/'performance-survey').glob('part-*/*.json')))
controls={r['id']:r for r in json.loads((w/'CONTROL_FINAL_AUTHORED.json').read_text())}
for folder in ('performance-repairs','lead-level-survey','lead-tone-survey','lead-pulse-survey'):
 for path in sorted((w/folder).rglob('collection-max_*.json')):
  for row in json.loads(path.read_text()):raw[row['id']]=row
assert set(raw)==set(controls)==set(range(1,401)),(len(raw),len(controls))
for i,row in controls.items():
 assert row['passed'] and not row['failures'],(i,row['failures'])
 assert row['metrics']['repeat_variation']<1e-6,(i,'non-repeatable control baseline')
 assert all(row['metrics'][key]['audible_change'] for key in ['freeMacro0','freeMacro1','freeMacro2','macro0','macro1','macro2'])
 combined=raw[i]['metrics'];combined['level_macro_tested']=True
 for key,value in row['metrics'].items():
  if isinstance(value,dict) and 'peak' in value:
   scene=copy.deepcopy(value)
   for peak in ('peak','pre_safety_peak','true_peak_4x'):scene[peak]*=10**(2/20)
   combined['control_'+key]=scene
report=review.review(recipes,raw,review.RELEASE_TARGETS)
(w/'PERFORMANCE_LEVEL_REVIEW.json').write_text(json.dumps(report,indent=2)+'\n')
result=review.calibrate(copy.deepcopy(recipes),report)
for row in result:
 if row['macro_labels'][0]=='TONE':row['description']=row.get('description','').replace('OPEN for filter brightness','TONE for harmonic colour')
(ROOT/'native-vst3/Presets/Factory400/Recipes.json').write_text(json.dumps(result,indent=2)+'\n')
print('Calibrated',len(result),'presets using maximum-velocity stress and six independent controls; final re-render required.')
