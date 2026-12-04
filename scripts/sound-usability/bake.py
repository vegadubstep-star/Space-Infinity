"""Bake only explicitly reviewed recipe changes into bundled banks, not user files.
Keep previous hashes so clean installations upgrade; owner edits remain protected.
"""
import json,struct,zipfile,hashlib,xml.etree.ElementTree as E
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'native-vst3/Presets'
recipes=json.loads((ROOT/'scripts/sound-usability/Recipes.json').read_text());catalog=json.loads((BASE/'Installed094.json').read_text())
TAG='Studio Workflow 2026';prefix=lambda source:'freeMacroTarget'+str(source) if source<3 else 'performanceFlexTarget'+str(source-6)
depth=lambda source:'freeMacroDepth'+str(source) if source<3 else 'performanceFlexDepth'+str(source-6)
def xml_patch(x,r):
 x.set('signalFlowRevision','1')
 if r.get('description'):x.set('factoryDescription',r['description'])
 for i,label in enumerate(r['macro_labels']):x.set('macroLabel'+str(i),label)
 for source in (0,1,2,7,8):
  for slot in range(16):x.set(prefix(source)+'_'+str(slot),'')
 values=dict(r['settings']);slots={}
 for route in r['routes']:
  source=route['source'];slot=slots.get(source,0);slots[source]=slot+1
  x.set(prefix(source)+'_'+str(slot),route['target']);values[depth(source)+'_'+str(slot)]=route['depth']
 for id,value in values.items():
  node=x.find(f"PARAM[@id='{id}']")
  if node is None:node=E.SubElement(x,'PARAM',id=id)
  node.set('value',str(value))
 x.set('tags',', '.join(dict.fromkeys(x.get('tags','').split(', ')+[TAG])))
 return values
factory=BASE/'TranceFactoryBank.json';doc=json.loads(factory.read_text())
for i,r in enumerate(doc['presets'],1001):
 key='F'+str(i)
 if key not in recipes:continue
 recipe=recipes[key];r['settings'].update(recipe['settings']);r['description']=recipe.get('description',r.get('description',''));r['play']=recipe.get('description',r.get('play',''));r['macro_labels']=recipe['macro_labels'];r['signalFlowRevision']=1
 r['macros']=[m for m in r.get('macros',[]) if m['source'] not in (0,1,2,7,8)]+recipe['routes'];r['tags']=', '.join(dict.fromkeys(r.get('tags','').split(', ')+[TAG]))
 override=BASE/'Overrides'/f'{key}.sipreset'
 if override.exists():
  b=override.read_bytes();x=E.fromstring(b[8:8+struct.unpack('<I',b[4:8])[0]]);xml_patch(x,recipe);raw=E.tostring(x,encoding='utf-8');override.write_bytes(struct.pack('<II',0x21324356,len(raw))+raw+b'\0')
factory.write_text(json.dumps(doc,indent=2)+'\n');banks={}
for folder,name in [('Heritage200','SPACE_INFINITY_Heritage_200.zip'),('Lush20','SPACE_INFINITY_Lush_Trance_20.zip'),('UserVoices093','SPACE_INFINITY_Orbit_Voices.zip')]:
 file=BASE/folder/name
 with zipfile.ZipFile(file) as z:payload={n:z.read(n) for n in z.namelist()}
 manifest=json.loads(payload['Bank.json']);count=0
 for row in manifest['presets']:
  key='Uuser_'+manifest['id']+'_'+row['id']
  if key not in recipes:continue
  b=payload[row['file']];x=E.fromstring(b[8:8+struct.unpack('<I',b[4:8])[0]]);values=xml_patch(x,recipes[key]);raw=E.tostring(x,encoding='utf-8');data=struct.pack('<II',0x21324356,len(raw))+raw+b'\0'
  old=row['sha256'];row['previous_sha256s']=list(dict.fromkeys([old]+row.get('previous_sha256s',[])))[:32];row['previous_sha256']=old;row['sha256']=hashlib.sha256(data).hexdigest();row['tags']=x.get('tags');payload[row['file']]=data;count+=1
 manifest['format']='SPACE_INFINITY_BANK_V2';manifest['minimum_version']='0.9.6';manifest['sound_revision']=TAG;payload['Bank.json']=(json.dumps(manifest,indent=2)+'\n').encode()
 with zipfile.ZipFile(file,'w',zipfile.ZIP_DEFLATED,compresslevel=7) as z:
  for n,data in payload.items():
   info=zipfile.ZipInfo(n,date_time=(2026,12,3,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED;z.writestr(info,data)
 sha=hashlib.sha256(file.read_bytes()).hexdigest();file.with_suffix('.zip.sha256').write_text(sha+'  '+name+'\n');banks[name]={'count':count,'sha256':sha}
 design=BASE/folder/('DESIGNS.json' if folder=='UserVoices093' else 'Designs.json');d=json.loads(design.read_text())
 for r in d['presets']:
  key='Uuser_'+manifest['id']+'_'+r['id']
  if key in recipes:r['settings'].update(recipes[key]['settings']);r['performance_routes']=recipes[key]['routes'];r['macro_labels']=recipes[key]['macro_labels']
 design.write_text(json.dumps(d,indent=2)+'\n')
for k,r in recipes.items():catalog['settings'][k].update(r['settings'])
catalog.pop('target_lufs',None);catalog['target_active_level_db']=-18;catalog['loudness_metric']='K-weighted 50 ms active-window level';catalog.update(version='0.9.8',revision=TAG,banks=banks);(BASE/'Installed094.json').write_text(json.dumps(catalog,indent=2)+'\n')
print('Baked',len(recipes),'revised presets with stable keys and safe update hashes')
