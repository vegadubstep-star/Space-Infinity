"""Give overly closed lead/pluck interpretations a useful loading position.

Keep the source voice and full macro travel; changing the saved OPEN position
requires new control/headroom checks, followed by gain recalibration.
"""
from pathlib import Path
import argparse,copy,json,sys
from reconstruct_uploads import ROOT
sys.path.insert(0,str(ROOT/'scripts/anthem-bank'))
import build as bank

def main():
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('level_review',type=Path);p.add_argument('output',type=Path);p.add_argument('--controls',type=Path);a=p.parse_args();a.output.mkdir(exist_ok=True)
 rows=json.loads((a.source/'Recipes.json').read_text());origins=json.loads((a.source/'ORIGINS_PRIVATE.json').read_text());review=json.loads(a.level_review.read_text());changes=[]
 controls={r['id']:r for r in json.loads(a.controls.read_text())} if a.controls else {}
 for level,row,origin in zip(review['presets'],rows,origins):
  assert level['name']==row['name'] and level['id']==origin['slot']
  if row['category'] not in ('Leads','Plucks') or level['predicted_normal_lufs']>=(-26 if row['category']=='Leads' else -27):continue
  assert row['macro_labels'][0]=='OPEN' and row['settings'].get('freeMacro0',0)<.5
  value=.6 if row['category']=='Leads' else .35;row['settings']['freeMacro0']=value
  compensation=0.
  if controls:
   measured=controls[level['id']]['metrics'];assert measured['freeMacro0']['test_endpoint']==1
   compensation=min(18,max(0,measured['freeMacro0']['lufs']-measured['normal']['lufs']-2))
   assert not any(r['source']==0 and r['target']=='presetTrim' for r in row['routes'])
   if compensation:row['routes'].append(dict(source=0,target='presetTrim',depth=-compensation/(bank.INVENTORY['presetTrim']['maximum']-bank.INVENTORY['presetTrim']['minimum'])))
  row['description']='Brighter OPEN starting position, with gain compensation as it opens. Turn OPEN down for the tighter, darker source colour; SPACE adds the stereo tail.' if controls else 'Loads with a brighter OPEN position. Turn OPEN down for the tighter, darker source colour; SPACE adds the stereo tail.'
  origin['factory_starting_position_adjustment']=dict(freeMacro0=value,open_compensation_db=compensation,reason='The fully closed source starting point was too quiet for its musical role. Original darker setting remains at OPEN zero; gain compensation keeps the opening movement more even.')
  changes.append(dict(id=level['id'],name=row['name'],category=row['category'],freeMacro0=value,open_compensation_db=compensation,previous_predicted_lufs=level['predicted_normal_lufs']))
 assert len(changes)==15
 (a.output/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');(a.output/'ORIGINS_PRIVATE.json').write_text(json.dumps(origins,indent=2)+'\n');(a.output/'DEFAULT_REFINEMENTS.json').write_text(json.dumps(changes,indent=2)+'\n');(a.output/'CHANGED_FOCUS.json').write_text(json.dumps({str(r['id']):r['name'] for r in changes},indent=2)+'\n');bank.build(rows,a.output/'Candidates.zip',factory_resources=True)
 print('Prepared',len(changes),'more useful OPEN starting positions; native rechecks required')
if __name__=='__main__':main()
