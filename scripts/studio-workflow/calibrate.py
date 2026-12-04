"""Calibrate factory defaults and Open endpoint compensation from native renders."""
import json,math,sys
from pathlib import Path
root=Path(__file__).resolve().parents[2];work=Path(sys.argv[1]);rows=[]
for p in sorted(work.glob('part-*/Measurements.json')):rows+=json.loads(p.read_text())['presets']
path=root/'scripts/sound-usability/Recipes.json';recipes=json.loads(path.read_text());assert len(rows)==300 and {r['key'] for r in rows}==set(recipes)
changes=[]
for row in rows:
 r=recipes[row['key']];p=row['phrase'];headroom=min(20*math.log10(.90/max(1e-12,p['pre_safety_peak'])),20*math.log10(.90/max(1e-12,p['true_peak_4x'])))
 change=min(-18-p['active_level_db'],headroom);base=row['settings']['presetReferenceGain'];r['settings']['presetReferenceGain']=round(max(-48,min(24,base+change)),6)
 full=row.get('open_full');mid=row.get('open_mid');comp=0;substitution=None
 mode=int(row['settings'].get('characterFilterMode',0));mode=mode+6 if mode else int(row['settings']['filterMode'])
 if mode in (2,9,3,10):
  for route in r['routes']:
   if route['source']==0 and route['target']=='cutoff':
    cutoff=row['settings']['cutoff'];route['depth']=round(-max(0,cutoff-max(100,cutoff*.65))/15920 if mode in (2,9) else min(350,cutoff*.2)/15920,6)
    substitution='High-pass opens toward the fundamental; band-pass uses a restrained centre-frequency movement. Final renders validate the changed response.'
 if full and not substitution:
  comp=max(-6,min(1.5,p['active_level_db']-full['active_level_db']))
  routes=[x for x in r['routes'] if x['source']==0 and x['target']=='presetTrim']
  if routes:routes[0]['depth']=round(max(-.20,min(.10,routes[0]['depth']+comp/48)),6)
  elif abs(comp)>.05:r['routes'].append({'source':0,'target':'presetTrim','depth':round(comp/48,6)})
 changes.append({'key':row['key'],'name':row['name'],'default_gain_change_db':change,'open_additional_compensation_db':comp,'open_filter_type_adjustment':substitution,'predicted_open_difference_db':full['active_level_db']-p['active_level_db']+comp if full and not substitution else None,'predicted_mid_difference_db':mid['active_level_db']-p['active_level_db']+comp*.5 if mid and not substitution else None,'headroom_limited':headroom<-18-p['active_level_db']})
path.write_text(json.dumps(recipes,indent=2)+'\n');(root/'docs/studio-workflow/CALIBRATION.json').write_text(json.dumps({'presets':300,'target_active_level_db':-18,'default_peak_ceiling':.90,'method':'Native matched-note default/Open-half/Open-full scenes; static reference trim and bounded preset-aware Open compensation, with independent post-bake validation.','changes':changes},indent=2)+'\n')
print('Calibrated 300 defaults and measured Open endpoint compensation')
