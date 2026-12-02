"""Derive static loudness trims from revised native phrase and macro/chord renders."""
import json,math
from pathlib import Path
work=Path('/workspace/work/overhaul20261202');rows=[]
for p in work.glob('tone-*/Measurements.json'):rows+=json.loads(p.read_text())['presets']
repair=work/'bass-repair/Measurements.json'
if repair.exists():
 revised={r['key']:r for r in json.loads(repair.read_text())['presets']};rows=[revised.get(r['key'],r) for r in rows]
acid=work/'acid-repair/Measurements.json'
if acid.exists():
 revised={r['key']:r for r in json.loads(acid.read_text())['presets']};rows=[revised.get(r['key'],r) for r in rows]
assert len(rows)==300 and len({r['key'] for r in rows})==300,'Wait for complete revised-bank measurements'
plan=json.loads((work/'Plan.json').read_text());limits=[];errors=[]
for r in rows:
 for id,v in plan[r['key']].items():
  if id=="presetReferenceGain":continue
  if abs(r['settings'].get(id,-999)-v)>max(.00015,abs(v)*.000001):errors.append({'key':r['key'],'id':id,'actual':r['settings'].get(id),'expected':v})
 maximum=r['phrase']['pre_safety_peak'];tp=r['phrase']['true_peak_4x']
 headroom=min(20*math.log10(.95/max(maximum,1e-12)),20*math.log10(.94/max(tp,1e-12)))
 gain=min(-18-r['phrase']['lufs'],headroom);gain=max(-48,min(24,gain))
 plan[r['key']]['presetReferenceGain']=round(gain,6)
 limits.append({'key':r['key'],'name':r['name'],'reference_gain':gain,'predicted_lufs':r['phrase']['lufs']+gain,'headroom_limited':headroom < -18-r['phrase']['lufs'], 'stress_uses_safety': r['stress']['pre_safety_peak']*10**(gain/20)>.99})
(work/'Tone.json').write_text(json.dumps({'presets':rows},indent=2));(work/'SourceErrors.json').write_text(json.dumps(errors,indent=2));assert not errors,errors[:5]
(work/'Plan.json').write_text(json.dumps(plan,indent=2));(work/'LevelPlan.json').write_text(json.dumps({'target_lufs':-18,'presets':limits},indent=2))
print('Static gain plan for all 300 presets;',sum(r['headroom_limited'] for r in limits),'limited by default-note headroom; macro/chord extremes use the existing clean output safety stage')
