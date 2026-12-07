"""Balance measured live OPEN sweeps, preserving default preset levels.

Only the existing post-FX trim assignment changes. At a default OPEN value of
zero this is a no-op; for positive values it can only reduce output gain.
Each edited state must subsequently be rendered again by the native auditor.
"""
import argparse,json,math
from pathlib import Path
from review import read_reports
def balance(recipes,reports):
 changes=[]
 for i,row in enumerate(recipes,1):
  if row['macro_labels'][0]!='OPEN' or row['settings'].get('freeMacro0',0)!=0:continue
  metrics=reports[i]['metrics']
  if 'sweep' not in metrics:continue
  envelope=metrics['sweep']['envelope'];early=sum(envelope[1:3])/2;late=sum(envelope[10:13])/3
  growth=20*math.log10(max(1.e-12,late)/max(1.e-12,early))
  if growth<=4:continue
  trim=next((r for r in row['routes'] if r['source']==0 and r['target']=='presetTrim'),None)
  if trim is None:continue
  extra=min(12,(growth-2)/.75)
  before=trim['depth'];trim['depth']-=extra/48
  assert -1<=trim['depth']<=1
  changes.append(dict(id=i,name=row['name'],sweep_growth_before_db=growth,extra_trim_at_full_open_db=-extra,previous_normalised_depth=before,new_normalised_depth=trim['depth'],default_sound_unchanged=True))
 return recipes,changes
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('recipes',type=Path);p.add_argument('reports',nargs='+',type=Path);p.add_argument('--output',type=Path,required=True);p.add_argument('--changes',type=Path,required=True);a=p.parse_args()
 recipes,changes=balance(json.loads(a.recipes.read_text()),read_reports(a.reports));a.output.write_text(json.dumps(recipes,indent=2)+'\n');a.changes.write_text(json.dumps(changes,indent=2)+'\n');print('Balanced',len(changes),'measured OPEN sweeps; native re-render required.')
