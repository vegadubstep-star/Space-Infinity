"""Verify fresh native renders of the baked, automatically installed 300 bank."""
import json,hashlib,math,zipfile,gzip,shutil
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2];w=Path('/workspace/work/overhaul20261202');rows=[]
for p in w.glob('final-*/Measurements.json'):rows+=json.loads(p.read_text())['presets']
plan=json.loads((w/'Plan.json').read_text());assert len(rows)==300 and {r['key'] for r in rows}==set(plan),'Final native renders incomplete'
catalog=json.loads((ROOT/'native-vst3/Presets/Installed094.json').read_text());hashes={};bankhashes={};errors=[]
for folder,name in [('Heritage200','SPACE_INFINITY_Heritage_200.zip'),('Lush20','SPACE_INFINITY_Lush_Trance_20.zip'),('UserVoices093','SPACE_INFINITY_Orbit_Voices.zip')]:
 p=ROOT/'native-vst3/Presets'/folder/name;digest=hashlib.sha256(p.read_bytes()).hexdigest();assert digest==catalog['banks'][name]['sha256'];bankhashes[name]=digest
 with zipfile.ZipFile(p) as z:
  assert z.testzip() is None;m=json.loads(z.read('Bank.json'))
  for r in m['presets']:
   sha=hashlib.sha256(z.read(r['file'])).hexdigest();assert sha==r['sha256'];hashes['Uuser_'+m['id']+'_'+r['id']]=sha
base={r['key']:r for r in json.loads((w/'Baseline.json').read_text())['presets']};levels={r['key']:r for r in json.loads((w/'LevelPlan.json').read_text())['presets']};review={r['key']:r for r in json.loads((w/'Review.json').read_text())['presets']};out=[];prediction_warnings=[]
for r in rows:
 k=r['key']
 if r['file_sha256'] and r['file_sha256']!=hashes[k]:errors.append(k+': actual installed file hash differs from bundled source')
 for id,v in plan[k].items():
  actual=r['settings'].get(id)
  if actual is None or abs(actual-v)>max(.00015,abs(v)*.000001):errors.append(k+': '+id+' differs from reviewed settings')
 for scene in ('phrase','stress'):
  a=r[scene]
  if not all(math.isfinite(a[f]) for f in ('rms','lufs','peak','true_peak_4x','pre_safety_peak')) or a['rms']<1e-6:errors.append(k+': silent/nonfinite '+scene)
  if a['peak']>.95001 or a['true_peak_4x']>.99001:errors.append(k+': output ceiling exceeded '+scene)
 expected=levels[k]['predicted_lufs']
 if abs(r['phrase']['lufs']-expected)>1.1:
  # A unity-gain render already using the peak protector does not scale
  # linearly in LUFS. Accept that prediction limitation only when the final
  # patch is demonstrably constrained by its transient headroom. The actual
  # peak, true peak, audibility and parameter checks above still apply.
  a=r['phrase']
  if levels[k]['headroom_limited'] and a['pre_safety_peak']>=.94 and a['lufs']<-18:
   prediction_warnings.append({'key':k,'name':r['name'],'predicted_lufs':expected,'measured_lufs':a['lufs'],'pre_safety_peak':a['pre_safety_peak'],'reason':'Unity authoring capture engaged the peak protector, so its LUFS prediction was nonlinear. Final transient headroom is exhausted; raising static gain would require more limiting.'})
  else:errors.append(k+': final loudness differs materially from measured gain plan')
 out.append({'key':k,'name':r['name'],'role':review[k]['role'],'reference_direction':review[k]['reference_direction'],'before_lufs':base[k]['phrase']['lufs'],'final_lufs':r['phrase']['lufs'],'default_peak':r['phrase']['peak'],'default_true_peak_4x':r['phrase']['true_peak_4x'],'stress_true_peak_4x':r['stress']['true_peak_4x'],'stress_pre_safety_peak':r['stress']['pre_safety_peak'],'normal_reference_gain':plan[k]['presetReferenceGain'],'headroom_limited_default':levels[k]['headroom_limited'],'before_bands':base[k]['phrase']['band_energy_ratios'],'final_bands':r['phrase']['band_energy_ratios'],'source_file_sha256':r['file_sha256'],'changes':plan[k],'reasons':review[k]['reasons']})
report={'status':'passed' if not errors else 'failed','date':'2026-12-02','presets_freshly_rendered':300,'phrase_and_stress_scenes':600,'target_lufs':-18,'loudness_quantiles':np.percentile([r['final_lufs'] for r in out],[0,10,50,90,100]).tolist(),'maximum_default_true_peak_4x':max(r['default_true_peak_4x'] for r in out),'maximum_stress_true_peak_4x':max(r['stress_true_peak_4x'] for r in out),'stress_scenes_using_existing_output_safety':sum(r['stress_pre_safety_peak']>.99 for r in out),'bundled_bank_sha256s':bankhashes,'renderer_sha256':hashlib.sha256((w/'ReviewBank').read_bytes()).hexdigest(),'errors':errors,'prediction_warnings':prediction_warnings,'presets':out,'limitations':'Normal-playing perceived loudness is matched subject to transient headroom. Dense chords and macro extremes may engage the existing clean peak protector. The native single-register feature screen and programming references do not establish subjective perfection or an exact commercial-recording match. Linux native engine checks; no new Windows installer has been produced.'}
(w/'Verification.json').write_text(json.dumps(report,indent=2)+'\n');dst=ROOT/'docs/audit';(dst/'STUDIO_OVERHAUL_20261202_VERIFICATION.json').write_text(json.dumps(report,indent=2)+'\n')
with gzip.open(dst/'STUDIO_OVERHAUL_20261202_FINAL_NATIVE.json.gz','wb') as z:z.write(json.dumps({'presets':rows}).encode())
for src,name in [('Plan.json','PLAN'),('Review.json','PRESET_REVIEW'),('SampleStarts.json','SAMPLE_STARTS'),('Similarity.json','SIMILARITY'),('LevelPlan.json','LEVEL_PLAN')]:shutil.copy2(w/src,dst/f'STUDIO_OVERHAUL_20261202_{name}.json')
print(json.dumps({k:report[k] for k in ('status','presets_freshly_rendered','loudness_quantiles','maximum_default_true_peak_4x','maximum_stress_true_peak_4x','stress_scenes_using_existing_output_safety','errors')},indent=2));assert not errors,errors[:10]
