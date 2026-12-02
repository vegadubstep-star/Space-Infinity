"""Derive static loudness trims from revised native phrase and macro/chord renders."""
import json,math
from pathlib import Path
work=Path('/workspace/work/overhaul20261202');rows=[]
for p in work.glob('tone-*/Measurements.json'):rows+=json.loads(p.read_text())['presets']
assert len(rows)==300 and len({r['key'] for r in rows})==300,'Wait for complete revised-bank measurements'
plan=json.loads((work/'Plan.json').read_text());limits=[];errors=[]
for r in rows:
 for id,v in plan[r['key']].items():
  if abs(r['settings'].get(id,-999)-v)>max(.00015,abs(v)*.000001):errors.append({'key':r['key'],'id':id,'actual':r['settings'].get(id),'expected':v})
 maximum=max(r[t]['pre_safety_peak'] for t in ('phrase','stress'));tp=max(r[t]['true_peak_4x'] for t in ('phrase','stress'))
 headroom=min(20*math.log10(.95/max(maximum,1e-12)),20*math.log10(.94/max(tp,1e-12)))
 gain=min(-20-r['phrase']['lufs'],headroom);gain=max(-48,min(24,gain))
 plan[r['key']]['presetReferenceGain']=round(gain,6)
 limits.append({'key':r['key'],'name':r['name'],'reference_gain':gain,'predicted_lufs':r['phrase']['lufs']+gain,'headroom_limited':gain<headroom+.0001})
(work/'Tone.json').write_text(json.dumps({'presets':rows},indent=2));(work/'SourceErrors.json').write_text(json.dumps(errors,indent=2));assert not errors,errors[:5]
(work/'Plan.json').write_text(json.dumps(plan,indent=2));(work/'LevelPlan.json').write_text(json.dumps({'target_lufs':-20,'presets':limits},indent=2))
print('Static gain plan for all 300 presets;',sum(r['headroom_limited'] for r in limits),'limited by stress headroom')
