"""Verify the final installed bank; spectral features screen similarity, not taste."""
import json,math,gzip,sys,hashlib,zipfile
from pathlib import Path
from datetime import datetime,timezone
import numpy as np
root=Path(__file__).resolve().parents[2];work=Path(sys.argv[1]);rows=[];versions=set()
for path in sorted(work.glob('part-*/Measurements.json')):
 doc=json.loads(path.read_text());rows+=doc['presets'];versions.add(doc['version'])
recipes=json.loads((root/'scripts/sound-usability/Recipes.json').read_text());assert len(rows)==300 and {r['key'] for r in rows}==set(recipes)
errors=[];vectors=[];summary=[];source_hashes={};scene_count=0
catalog=json.loads((root/'native-vst3/Presets/Installed094.json').read_text())
for folder,name in [('Heritage200','SPACE_INFINITY_Heritage_200.zip'),('Lush20','SPACE_INFINITY_Lush_Trance_20.zip'),('UserVoices093','SPACE_INFINITY_Orbit_Voices.zip')]:
 file=root/'native-vst3/Presets'/folder/name
 assert hashlib.sha256(file.read_bytes()).hexdigest()==catalog['banks'][name]['sha256']
 with zipfile.ZipFile(file) as archive:
  assert archive.testzip() is None
  bank=json.loads(archive.read('Bank.json'))
  for preset in bank['presets']:
   digest=hashlib.sha256(archive.read(preset['file'])).hexdigest();assert digest==preset['sha256']
   source_hashes['Uuser_'+bank['id']+'_'+preset['id']]=digest
for r in rows:
 if r['file_sha256'] and source_hashes.get(r['key'])!=r['file_sha256']:errors.append(r['key']+' installed bytes differ from bundled source')
 if r.get('signal_flow_revision')!=1:errors.append(r['key']+' is not using the revised signal flow')
 scenes=('phrase','stress','open_mid','open_full') if 'open_full' in r else ('phrase','stress')
 scene_count+=len(scenes)
 for scene in scenes:
  x=r[scene]
  if not all(math.isfinite(x[f]) for f in ('lufs','active_level_db','peak','true_peak_4x','rms')) or x['rms']<1e-6:errors.append(r['key']+' silent or nonfinite '+scene)
  if x['peak']>.9501 or x['true_peak_4x']>.9901:errors.append(r['key']+' clipping '+scene)
 for id,value in recipes[r['key']]['settings'].items():
  if abs(r['settings'][id]-value)>max(.00015,abs(value)*1e-6):errors.append(r['key']+' wrong installed setting '+id)
 if 'performance_routes' in r:
  expected={(x['source'],x['target']):x['depth'] for x in recipes[r['key']]['routes']}
  actual={(x['source'],x['target']):x['depth'] for x in r['performance_routes']}
  if expected.keys()!=actual.keys() or any(abs(actual[k]-v)>.00015 for k,v in expected.items() if k in actual):errors.append(r['key']+' installed performance routes differ from recipe')
  if r.get('host_parameter_count')!=10532:errors.append(r['key']+' host parameter inventory changed')
 parts=[]
 for field,weight in [('spectrum_profile',.5),('transient_profile',.2),('envelope_profile',.3)]:
  x=np.asarray(r['phrase'][field],float);parts.extend(x/max(np.linalg.norm(x),1e-20)*math.sqrt(weight))
 v=np.asarray(parts);vectors.append(v/max(np.linalg.norm(v),1e-20))
 p=r['phrase'];summary.append({'key':r['key'],'name':r['name'],'category':r['category'],'lufs':p['lufs'],'active_level_db':p['active_level_db'],'peak':p['peak'],'true_peak':p['true_peak_4x'],'stress_true_peak':r['stress']['true_peak_4x'],'stress_pre_safety_peak':r['stress']['pre_safety_peak'],'bass_and_mid_energy':p['band_energy_ratios'][:4]})
scores=np.asarray(vectors)@np.asarray(vectors).T;pairs=[]
for i in range(len(rows)):
 for j in range(i):
  if scores[i,j]>.9985:pairs.append({'a':rows[i]['key'],'name_a':rows[i]['name'],'b':rows[j]['key'],'name_b':rows[j]['name'],'score':float(scores[i,j])})
report={'status':'passed' if not errors else 'failed','date':datetime.now(timezone.utc).date().isoformat(),'native_versions':sorted(versions),'presets':300,'scenes':600,'target_active_level_db':-18,'calibration_metric':'K-weighted 50 ms active-window level, absolute and relative gating; standard 400 ms LUFS retained as a separate diagnostic','lufs_quantiles':np.percentile([r['lufs'] for r in summary],[0,10,50,90,100]).tolist(),'active_level_quantiles':np.percentile([r['active_level_db'] for r in summary],[0,10,50,90,100]).tolist(),'maximum_true_peak':max(max(r['true_peak'],r['stress_true_peak']) for r in summary),'stress_safety_engagement':sum(r['stress_pre_safety_peak']>.99 for r in summary),'similarity_candidates':pairs,'errors':errors,'bundled_bank_sha256s':{k:v['sha256'] for k,v in json.loads((root/'native-vst3/Presets/Installed094.json').read_text())['banks'].items()},'measurements':summary,'limits':'48 kHz authoring; active-note level and conventional gated LUFS are distinct metrics. Static matching is approximate across different articulations and playing densities; default note phrase and three-register maximum-velocity/macro/chord stress. A single feature screen cannot establish perceptual uniqueness or subjective perfection; headroom limits matching of very transient sounds.'}
report['scenes']=scene_count
report['maximum_true_peak']=max(r[s]['true_peak_4x'] for r in rows for s in ('phrase','stress','open_mid','open_full') if s in r)
if all('open_full' in r for r in rows):
 report['open_macro_difference_db']={s:np.percentile([r[s]['active_level_db']-r['phrase']['active_level_db'] for r in rows],[0,10,50,90,100]).tolist() for s in ('open_mid','open_full')}
 report['open_macro_limits']='Measured at 0%, 50% and 100% with matched notes. Bounded compensation reduces level changes; it is not dynamic normalization or a guarantee for every playing style.'
 recheck_path=root/'docs/studio-workflow/FILTER_OPEN_RECHECK.json'
 if recheck_path.exists():
  recheck=json.loads(recheck_path.read_text())
  if recheck['status']=='native_recheck_passed':report['filter_endpoint_rechecks']={'presets':recheck['presets'],'supplemental_scenes':recheck['supplemental_scenes'],'retained_final_scenes':scene_count}
dst=root/'docs/sound-usability';dst.mkdir(exist_ok=True);(dst/'BANK_REPORT.json').write_text(json.dumps(report,indent=2)+'\n')
with gzip.open(dst/'NATIVE_MEASUREMENTS.json.gz','wb') as z:z.write(json.dumps({'presets':rows}).encode())
print(json.dumps({k:v for k,v in report.items() if k!='measurements'},indent=2));assert not errors,errors[:10]
