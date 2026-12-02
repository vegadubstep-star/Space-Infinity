"""Screen rendered default-phrase spectral/transient/contour similarities.
This flags candidates for design review; it is not a listening-test verdict.
"""
import json
from pathlib import Path
import numpy as np
w=Path('/workspace/work/overhaul20261202');rows=[]
for p in w.glob('tone-*/Measurements.json'):rows+=json.loads(p.read_text())['presets']
repair=w/'bass-repair/Measurements.json'
if repair.exists():
 overrides={r['key']:r for r in json.loads(repair.read_text())['presets']};rows=[overrides.get(r['key'],r) for r in rows]
acid=w/'acid-repair/Measurements.json'
if acid.exists():
 overrides={r['key']:r for r in json.loads(acid.read_text())['presets']};rows=[overrides.get(r['key'],r) for r in rows]
final=[]
for p in w.glob('final-*/Measurements.json'):final+=json.loads(p.read_text())['presets']
if len(final)==300:rows=final
assert len(rows)==300
v=[]
for r in rows:
 a=r['phrase'];parts=[]
 for field,weight in [('spectrum_profile',.5),('transient_profile',.2),('envelope_profile',.3)]:
  x=np.asarray(a[field],float);parts.extend(x/max(np.linalg.norm(x),1e-20)*np.sqrt(weight))
 x=np.asarray(parts);v.append(x/max(np.linalg.norm(x),1e-20))
scores=np.asarray(v)@np.asarray(v).T;pairs=[]
for i,r in enumerate(rows):
 for j in range(i):
  if scores[i,j]>.9985:pairs.append({'a':r['key'],'name_a':r['name'],'category_a':r['category'],'b':rows[j]['key'],'name_b':rows[j]['name'],'category_b':rows[j]['category'],'score':float(scores[i,j])})
pairs.sort(key=lambda r:-r['score']);report={'presets_screened':300,'threshold':.9985,'features':'64 log spectral bands, first 200 ms transient spectrum, 48 amplitude-contour windows; real native phrase renders','candidates':pairs,'limitations':'Single-register objective screening flags possible overlap. It cannot establish perceptual uniqueness for every melody, register and macro setting.'}
(w/'Similarity.json').write_text(json.dumps(report,indent=2));print(json.dumps(pairs[:20],indent=2));print(len(pairs),'close candidates')
