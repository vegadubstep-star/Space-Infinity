"""Derive static, headroom-constrained gain changes from real native renders."""
import json,math,sys
from pathlib import Path
root=Path(__file__).resolve().parents[2];work=Path(sys.argv[1]);rows=[]
for path in sorted(work.glob('part-*/Measurements.json')):rows+=json.loads(path.read_text())['presets']
recipe_path=root/'scripts/sound-usability/Recipes.json';recipes=json.loads(recipe_path.read_text());assert {r['key'] for r in rows}==set(recipes) and len(rows)==300
plan=[]
for row in rows:
 p=row['phrase'];level=p['active_level_db'];headroom=min(20*math.log10(.90/max(1e-12,p['pre_safety_peak'])),20*math.log10(.90/max(1e-12,p['true_peak_4x'])))
 change=min(-18-level,headroom);base=row['settings']['presetReferenceGain'];value=round(max(-48,min(24,base+change)),6)
 recipes[row['key']]['settings']['presetReferenceGain']=value
 plan.append({'key':row['key'],'name':row['name'],'measured_lufs':p['lufs'],'measured_active_level_db':level,'change_db':value-base,'reference_gain':value,'predicted_lufs':p['lufs']+value-base,'predicted_active_level_db':level+value-base,'headroom_limited':headroom<-18-level})
recipe_path.write_text(json.dumps(recipes,indent=2)+'\n');(work/'Calibration.json').write_text(json.dumps({'target_active_level_db':-18,'metric':'K-weighted 50 ms active-window level; conventional 400 ms LUFS also measured','default_peak_ceiling':.9,'presets':plan},indent=2)+'\n')
print('Calibrated',len(plan),'sounds;',sum(r['headroom_limited'] for r in plan),'constrained by transient headroom')
