"""Refine factory acid trims from actual final output after the cutoff-link repair.
Only the final output trim changes; archive banks and other factory designs stay intact.
"""
import json,math,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[2];w=Path('/workspace/work/overhaul20261202');rows={}
for f in w.glob('final-*/Measurements.json'):rows.update({r['key']:r for r in json.loads(f.read_text())['presets']})
plan=json.loads((w/'Plan.json').read_text());levels=json.loads((w/'LevelPlan.json').read_text());lp={r['key']:r for r in levels['presets']};corrections=[]
for key,settings in plan.items():
 if not key.startswith('F') or settings.get('distFollowCutoff')!=1:continue
 r=rows[key];a=r['phrase'];old=r['settings']['presetReferenceGain']
 assert abs(old-settings['presetReferenceGain'])<.0001,'Already refined: rerender before running again'
 headroom=min(20*math.log10(.95/max(a['pre_safety_peak'],1e-12)),20*math.log10(.94/max(a['true_peak_4x'],1e-12)))
 delta=min(-18-a['lufs'],headroom);new=round(max(-48,min(24,old+delta)),6);settings['presetReferenceGain']=new
 lp[key].update(reference_gain=new,predicted_lufs=a['lufs']+new-old,headroom_limited=headroom < -18-a['lufs'],stress_uses_safety=r['stress']['pre_safety_peak']*10**((new-old)/20)>.99)
 corrections.append({'key':key,'name':r['name'],'measured_lufs_before':a['lufs'],'old_reference_gain':old,'new_reference_gain':new,'correction_db':new-old})
f=root/'native-vst3/Presets/TranceFactoryBank.json';doc=json.loads(f.read_text())
for i,r in enumerate(doc['presets'],1001):
 key='F'+str(i)
 if key not in {r['key'] for r in corrections}:continue
 r['settings']['presetReferenceGain']=plan[key]['presetReferenceGain'];r['design_hash']=hashlib.sha256(json.dumps({k:r.get(k) for k in ('settings','macros','lfo')},sort_keys=True).encode()).hexdigest()
f.write_text(json.dumps(doc,indent=2)+'\n');f=root/'native-vst3/Presets/Installed094.json';catalog=json.loads(f.read_text())
for r in corrections:catalog['settings'][r['key']]['presetReferenceGain']=r['new_reference_gain']
f.write_text(json.dumps(catalog,indent=2)+'\n');(w/'Plan.json').write_text(json.dumps(plan,indent=2));(w/'LevelPlan.json').write_text(json.dumps(levels,indent=2));(w/'FinalAcidLevelCorrections.json').write_text(json.dumps(corrections,indent=2));print(json.dumps(corrections,indent=2))
