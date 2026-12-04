"""Finish filter-specific Open compensation from their measured changed response.
Run once after the complete first post-bake render, then bake and re-render the
listed keys. The default sound is unchanged: source 0 remains at zero on load.
"""
import argparse,json
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('measurements',type=Path);args=parser.parse_args();root=Path(__file__).resolve().parents[2]
rows={}
for p in args.measurements.glob('part-*/Measurements.json'):
 for row in json.loads(p.read_text())['presets']:rows[row['key']]=row
assert len(rows)==300
calibration=json.loads((root/'docs/studio-workflow/CALIBRATION.json').read_text());path=root/'scripts/sound-usability/Recipes.json';recipes=json.loads(path.read_text());changes=[]
for entry in calibration['changes']:
 if not entry['open_filter_type_adjustment']:continue
 key=entry['key'];row=rows[key];residual=row['open_full']['active_level_db']-row['phrase']['active_level_db'];correction=max(-6,min(1.5,-residual));recipe=recipes[key]
 if abs(correction)>.05:
  matches=[r for r in recipe['routes'] if r['source']==0 and r['target']=='presetTrim']
  if matches:matches[0]['depth']=round(max(-.20,min(.10,matches[0]['depth']+correction/48)),6)
  else:recipe['routes'].append({'source':0,'target':'presetTrim','depth':round(correction/48,6)})
 changes.append({'key':key,'name':row['name'],'measured_open_difference_db':residual,'added_compensation_db':correction if abs(correction)>.05 else 0,'default_unchanged':True})
path.write_text(json.dumps(recipes,indent=2)+'\n');(root/'docs/studio-workflow/FILTER_OPEN_RECHECK.json').write_text(json.dumps({'status':'requires_native_recheck','presets':len(changes),'changes':changes,'method':'Filter-aware movement was changed after the preliminary pass. Its new response is measured before adding bounded endpoint compensation; only these listed keys require re-rendering. Other preset payload hashes must remain identical.'},indent=2)+'\n');print('Prepared',len(changes),'filter-aware macro checks; default notes unchanged')
