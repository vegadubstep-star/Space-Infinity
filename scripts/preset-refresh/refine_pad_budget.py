"""Budget pad oscillator density and released voices; retain the 4x engine.

The existing stereo chorus and wet ambience remain intact. Every changed
state needs fresh native controls, headroom and overlapping-chord checks.
"""
from pathlib import Path
import argparse,copy,json,sys
from reconstruct_uploads import ROOT
sys.path.insert(0,str(ROOT/'scripts/anthem-bank'))
import build as bank

def main():
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(exist_ok=True)
 rows=json.loads((a.source/'Recipes.json').read_text());origins=json.loads((a.source/'ORIGINS_PRIVATE.json').read_text());changes=[]
 for i,row in enumerate(rows,1):
  if row['category']!='Pads':continue
  s=row['settings'];before=copy.deepcopy(s);s['ampLong']=0;s['release']=min(.35,s.get('release',.12))
  origins[i-1]['release_cpu_budget']='normal release at most 350 ms, maximum four active native oscillator reads'
  # Only native oscillator voices use this budget; sample roots, starts and
  # stereo samples remain unchanged. Modest unison plus the authored chorus
  # carries the width instead of overlapping large oscillator stacks.
  if s.get('source',0)==0:
   enabled={o:s.get(f'osc{o}Enabled',bank.BASE.get(f'osc{o}Enabled',0))>.5 for o in (1,2)}
   def count():return sum(s.get(f'osc{o}Unison',1) for o in (1,2) if enabled[o])
   while count()>4:
    active=[o for o in (1,2) if enabled[o] and s.get(f'osc{o}Unison',1)>1]
    o=max(active,key=lambda o:s.get(f'osc{o}Unison',1));s[f'osc{o}Unison']-=1
  fields={k:dict(before=before.get(k,bank.BASE.get(k)),after=v) for k,v in s.items() if before.get(k,bank.BASE.get(k))!=v}
  if fields:changes.append(dict(id=i,name=row['name'],fields=fields,reason='Shorter VCA tail and at most four active native oscillator reads; original chorus, reverb, filter and 4x engine retained.'))
 (a.output/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');(a.output/'ORIGINS_PRIVATE.json').write_text(json.dumps(origins,indent=2)+'\n');(a.output/'PAD_BUDGET_CHANGES.json').write_text(json.dumps(changes,indent=2)+'\n');(a.output/'CHANGED_FOCUS.json').write_text(json.dumps({str(r['id']):r['name'] for r in changes},indent=2)+'\n')
 bank.build(rows,a.output/'Candidates.zip',factory_resources=True)
 print('Prepared',len(changes),'pad budget changes; new native renders required')
if __name__=='__main__':main()
