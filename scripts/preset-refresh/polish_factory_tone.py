"""Small, explicit voice refinements after source and similarity selection."""
from pathlib import Path
import argparse,copy,hashlib,json,sys
from reconstruct_uploads import ROOT
sys.path.insert(0,str(ROOT/'scripts/anthem-bank'))
import build as bank

def main():
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(exist_ok=True)
 rows=json.loads((a.source/'Recipes.json').read_text());origins=json.loads((a.source/'ORIGINS_PRIVATE.json').read_text());changes=[]
 for i,row in enumerate(rows,1):
  s=row['settings']
  if row['name']=='Iron Saw Stack':
   assert row['category']=='Leads' and s.get('source',0)==0 and s.get('wave')==0 and s.get('osc1Unison')==5
   fields=dict(osc1Range=60,osc1Detune=.32,osc1Blend=.65,osc1Width=.72,osc1Rand=1,osc2Range=36,osc2Detune=.22,osc2Width=.5,osc2Rand=1)
   before={k:s.get(k,bank.BASE.get(k)) for k in fields};s.update(fields)
   row['description']='Wide saw stack with a centred attack. OPEN adds brilliance; SPACE grows the stereo tails.'
   changes.append(dict(id=i,name=row['name'],before=before,after=fields,voice_counts_unchanged=[s['osc1Unison'],s['osc2Unison']],reason='The existing five-voice saw had only 3.96 cents of outer spread. Use 19.2 cents and independent phases for a lush trance voice without adding oscillator reads.'))
 assert len(changes)==1
 (a.output/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');(a.output/'ORIGINS_PRIVATE.json').write_text(json.dumps(origins,indent=2)+'\n');(a.output/'TONE_REVIEW.json').write_text(json.dumps(changes,indent=2)+'\n');(a.output/'CHANGED_FOCUS.json').write_text(json.dumps({str(r['id']):r['name'] for r in changes},indent=2)+'\n')
 bank.build(rows,a.output/'Candidates.zip',factory_resources=True)
 print('Refined one five-plus-two-voice saw; all other selected state payloads retain their source settings')
if __name__=='__main__':main()
