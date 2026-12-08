"""Repair demonstrated dead WIDTH routes without reordering other assignments."""
from pathlib import Path
import argparse,copy,json,sys
from reconstruct_uploads import ROOT
sys.path.insert(0,str(ROOT/'scripts/anthem-bank'))
import build as bank

def main():
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(exist_ok=True)
 rows=json.loads((a.source/'Recipes.json').read_text());origins=json.loads((a.source/'ORIGINS_PRIVATE.json').read_text());changes=[]
 for i,row in enumerate(rows,1):
  s=row['settings'];routes=row['routes']
  if row['macro_labels'][0]=='LEVEL' and s.get('source',0)==0 and s.get('osc2Enabled',0) and s.get('mix',0)<.85 and not any(r['source']==7 and r['target']=='mix' for r in routes):
   routes.append(dict(source=7,target='mix',depth=.12));changes.append(dict(id=i,name=row['name'],reason='Width was changing the pan spread of a silent upper layer. Bring that existing quiet layer in, retaining the centred sub.'))
 (a.output/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');(a.output/'ORIGINS_PRIVATE.json').write_text(json.dumps(origins,indent=2)+'\n');(a.output/'REPAIRS.json').write_text(json.dumps(changes,indent=2)+'\n');(a.output/'CHANGED_FOCUS.json').write_text(json.dumps({str(r['id']):r['name'] for r in changes},indent=2)+'\n')
 bank.build(rows,a.output/'Candidates.zip',factory_resources=True)
 print('Repaired',len(changes),'LEVEL/Width assignments; all other settings and route order retained')
if __name__=='__main__':main()
