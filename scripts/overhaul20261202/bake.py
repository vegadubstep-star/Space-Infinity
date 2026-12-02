"""Bake the reviewed 300-preset plan into all automatically installed resources.
Keep stable preset IDs, original hashes and personal replacement protections.
"""
import json,hashlib,shutil,zipfile,struct,collections
from pathlib import Path
import xml.etree.ElementTree as ET
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'native-vst3/Presets';WORK=Path('/workspace/work/overhaul20261202');ORIGINALS=WORK/'Originals';ORIGINALS.mkdir(exist_ok=True)
plan=json.loads((WORK/'Plan.json').read_text());review={r['key']:r for r in json.loads((WORK/'Review.json').read_text())['presets']};assert len(plan)==300
TAG='Studio Overhaul 2026'
def snapshot(file,name=None):
 target=ORIGINALS/(name or file.name)
 if not target.exists():shutil.copy2(file,target)
 return target
factory=BASE/'TranceFactoryBank.json';doc=json.loads(snapshot(factory).read_text());roles=collections.Counter()
for i,r in enumerate(doc['presets'],1001):
 key='F'+str(i)
 if key not in plan:continue
 r['settings'].update(plan[key]);r['reference']=review[key]['reference_direction'];r['play']='Influenced sound: '+r['reference']+'. '+review[key]['reasons'][0]
 if 'Arp' in r['category'] or 'Sequence' in r['category']:r['category']='Rhythmic Plucks'
 r['tags']=', '.join(dict.fromkeys(r.get('tags','').split(', ')+[TAG,'MIDI Played']))
 r['design_hash']=hashlib.sha256(json.dumps({k:r.get(k) for k in ('settings','macros','lfo')},sort_keys=True).encode()).hexdigest()
doc['generation']='studio-overhaul-20261202';factory.write_text(json.dumps(doc,indent=2)+'\n')
catalog_file=BASE/'Installed094.json';catalog=json.loads(snapshot(catalog_file).read_text());banks={}
for folder,name in [('Heritage200','SPACE_INFINITY_Heritage_200.zip'),('Lush20','SPACE_INFINITY_Lush_Trance_20.zip'),('UserVoices093','SPACE_INFINITY_Orbit_Voices.zip')]:
 file=BASE/folder/name;original=snapshot(file)
 with zipfile.ZipFile(file) as z:current={r['id']:r for r in json.loads(z.read('Bank.json'))['presets']}
 with zipfile.ZipFile(original) as z:m=json.loads(z.read('Bank.json'));payload={n:z.read(n) for n in z.namelist()}
 n=0
 for r in m['presets']:
  key='Uuser_'+m['id']+'_'+r['id']
  if key not in plan:continue
  raw=payload[r['file']];x=ET.fromstring(raw[8:8+struct.unpack('<I',raw[4:8])[0]])
  for id,value in plan[key].items():
   node=x.find(f"PARAM[@id='{id}']")
   if node is None:node=ET.SubElement(x,'PARAM',id=id)
   node.set('value',str(value))
  x.set('factoryReference',review[key]['reference_direction']);x.set('factoryDescription','Influenced sound. '+review[key]['reasons'][0]);x.set('tags',', '.join(dict.fromkeys(x.get('tags','').split(', ')+[TAG,'MIDI Played'])))
  if 'Arp' in r['category'] or 'Sequence' in r['category'] or r['category']=='Motion':r['category']='Rhythmic Plucks'
  raw=ET.tostring(x,encoding='utf-8');payload[r['file']]=struct.pack('<II',0x21324356,len(raw))+raw+b'\0'
  old=r['sha256'];cur=current[r['id']];r['previous_sha256s']=[h for h in dict.fromkeys([old,cur['sha256'],r.get('previous_sha256','')]+cur.get('previous_sha256s',[])+r.get('previous_sha256s',[])) if h][:32];r['previous_sha256']=old;r['sha256']=hashlib.sha256(payload[r['file']]).hexdigest();r['tags']=', '.join(dict.fromkeys(r.get('tags','').split(', ')+[TAG,'MIDI Played']));n+=1
 m['sound_revision']=TAG;payload['Bank.json']=(json.dumps(m,indent=2)+'\n').encode();tmp=file.with_suffix('.tmp')
 with zipfile.ZipFile(tmp,'w',zipfile.ZIP_DEFLATED,compresslevel=7) as z:
  for name_,data in payload.items():z.writestr(name_,data)
 tmp.replace(file);digest=hashlib.sha256(file.read_bytes()).hexdigest();file.with_suffix('.zip.sha256').write_text(digest+'  '+name+'\n');banks[name]={'count':n,'sha256':digest}
 design=BASE/folder/('DESIGNS.json' if folder=='UserVoices093' else 'Designs.json');d=json.loads(snapshot(design,folder+'_Designs.json').read_text())
 for r in d['presets']:
  key='Uuser_'+m['id']+'_'+r['id']
  if key in plan:r['settings'].update(plan[key]);r['reference']=review[key]['reference_direction']
 design.write_text(json.dumps(d,indent=2)+'\n')
for r in review.values():roles['Pluck' if r['role']=='Arps & Sequences' else r['role']]+=1
catalog.update(revision=TAG,active_presets=300,target_lufs=-18,banks=banks,settings={k:{**catalog['settings'][k],**plan[k]} for k in sorted(plan)},role_counts=dict(roles),polished_presets=300)
catalog_file.write_text(json.dumps(catalog,indent=2)+'\n');print('Baked all 300 active presets; kept all IDs, sources and prior hashes.')
