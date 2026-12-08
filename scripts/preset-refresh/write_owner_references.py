"""Write the owner's private source map outside the public project/release."""
from pathlib import Path
import argparse,csv,json
from reconstruct_uploads import ROOT

def source_label(value):
 if isinstance(value,dict):
  filename=Path(str(value.get('file',value.get('bank','Supplied preset'))).replace('\\','/')).name
  details=[]
  if value.get('program') is not None:details.append('program '+str(value['program']))
  if value.get('name'):details.append(str(value['name']))
  if value.get('format'):details.append(str(value['format']))
  if value.get('author'):details.append('by '+str(value['author']))
  return filename+(' — '+'; '.join(details) if details else '')
 text=str(value)
 return Path(text.replace('\\','/')).name if text.startswith(('/workspace/','/tmp/')) or '\\' in text else text

def main():
 p=argparse.ArgumentParser();p.add_argument('selection',type=Path);p.add_argument('original_references',type=Path);p.add_argument('output',type=Path);p.add_argument('--owner-translations',type=Path);p.add_argument('--validated',action='store_true');a=p.parse_args()
 rows=json.loads((a.selection/'Recipes.json').read_text());origins=json.loads((a.selection/'ORIGINS_PRIVATE.json').read_text());references={r['Preset']:r['Inspiration'] for r in csv.DictReader(a.original_references.open())};renames=json.loads((ROOT/'docs/factory-400/PAD_RENAMES.json').read_text())['presets']
 for r in renames:
  if r['before'] in references:references[r['after']]=references[r['before']]
 translations={r['native_name']:r for r in json.loads(a.owner_translations.read_text())} if a.owner_translations else {}
 records=[]
 for i,(row,origin) in enumerate(zip(rows,origins),1):
  assert origin['name']==row['name'] and origin['slot']==i
  group=origin['source_group'];previous=origin['previous_native_name'];record=origin['source'];inspiration='';source='';note=''
  if group=='factory':
   inspiration=references.get(previous,'Original factory design / genre foundation; no individual recording attribution recorded')
   if previous in translations:
    t=translations[previous];source=t['source'];note='Current voice rebuilt from the supplied owner preset. Original musical inspiration shown separately; the synth engines differ.'
   else:source=previous;note='Retained and polished native factory design; inspiration is a reference target, not an audio-identity claim.'
  elif group=='serum1':
   source=record['source'];inspiration=previous.removeprefix('Archive ');note='Reconstructed from actual supplied preset data and resolved resources. Native filters, unison and effects approximate the source engine.'
  elif group=='ms20':
   source=record['source'];inspiration=previous;note='Native interpretation of the supplied MS-20 program. Selected patches have no unimplemented patch-panel cables; exact circuit/envelope differences remain.'
  else:
   source=record['source'];inspiration=record['source'];note='Playable single-note recording capture with a reviewed start and sustain loop. This is not a decoded preset-archive conversion.'
  if origin.get('factory_starting_position_adjustment'):
   setting=origin['factory_starting_position_adjustment'];note+=f" Factory OPEN starts at {setting['freeMacro0']:.0%}; its gain compensation is part of this adaptation."
  records.append(dict(ID=f'A{i:03d}',Category=row['category'],Preset=row['name'],Inspiration=source_label(inspiration),Source=source_label(source),Notes=note))
 a.output.mkdir(exist_ok=True);status='Validated factory selection' if a.validated else 'Working selection: final validation pending'
 text=['INFINITY — PRIVATE FACTORY PRESET REFERENCES',status,'','For the owner. Keep separate from public product pages and installer assets.','Inspiration identifies a source target or supplied design; it does not mean audio-identical reproduction.','']
 for category in ('Bass','Leads','Plucks','Pads','Stabs','Instruments','Arps'):
  group=[r for r in records if r['Category']==category];text+=['',f'{category.upper()} ({len(group)})','']
  for r in group:text += [f"{r['ID']}  {r['Preset']}",f"  Inspiration: {r['Inspiration']}",f"  Source: {r['Source']}",f"  {r['Notes']}",'']
 (a.output/'INFINITY_FACTORY_400_PRIVATE_REFERENCES.txt').write_text('\n'.join(text)+'\n')
 with (a.output/'INFINITY_FACTORY_400_PRIVATE_REFERENCES.csv').open('w',newline='') as f:
  writer=csv.DictWriter(f,fieldnames=list(records[0]));writer.writeheader();writer.writerows(records)
 print('Wrote private TXT/CSV mappings for',len(records),'presets; not part of the public installer')
if __name__=='__main__':main()
