"""Apply measured reference-gain changes only; preserve identities, assets and personal-edit upgrade hashes."""
import argparse,json,hashlib,zipfile,struct,shutil
from pathlib import Path
import xml.etree.ElementTree as ET
p=argparse.ArgumentParser();p.add_argument('plan',type=Path);p.add_argument('backup',type=Path);a=p.parse_args();root=Path(__file__).resolve().parents[2];base=root/'native-vst3/Presets';plan=json.loads(a.plan.read_text());a.backup.mkdir(parents=True,exist_ok=True);applied=set();proof=[]
def snapshot(file):
 out=a.backup/file.relative_to(base);out.parent.mkdir(parents=True,exist_ok=True)
 if not out.exists():shutil.copy2(file,out)
 return out
f=base/'TranceFactoryBank.json';snapshot(f);d=json.loads(f.read_text())
for i,r in enumerate(d['presets'],1001):
 key='F'+str(i)
 if key not in plan:continue
 assert abs(r['settings']['presetReferenceGain']-plan[key]['old_gain_db'])<.00001
 r['settings']['presetReferenceGain']=plan[key]['new_gain_db'];r['design_hash']=hashlib.sha256(json.dumps({k:r.get(k) for k in ('settings','macros','lfo')},sort_keys=True).encode()).hexdigest();applied.add(key)
f.write_text(json.dumps(d,indent=2)+'\n')
catalogue=base/'Installed094.json';snapshot(catalogue);catalog=json.loads(catalogue.read_text())
for folder,name in [('Heritage200','SPACE_INFINITY_Heritage_200.zip'),('Lush20','SPACE_INFINITY_Lush_Trance_20.zip'),('UserVoices093','SPACE_INFINITY_Orbit_Voices.zip')]:
 file=base/folder/name
 with zipfile.ZipFile(file) as z:manifest=json.loads(z.read('Bank.json'));payload={n:z.read(n) for n in z.namelist()};infos={i.filename:i for i in z.infolist()}
 changed=False
 for r in manifest['presets']:
  key='Uuser_'+manifest['id']+'_'+r['id']
  if key not in plan:continue
  if not changed:snapshot(file)
  changed=True;b=payload[r['file']];x=ET.fromstring(b[8:8+struct.unpack('<I',b[4:8])[0]]);node=x.find("PARAM[@id='presetReferenceGain']");assert node is not None and abs(float(node.get('value'))-plan[key]['old_gain_db'])<.00001
  # Imported sample/IR/wavetable/rack payloads must stay byte-for-byte identical.
  before={k:v for k,v in x.attrib.items()};node.set('value',str(plan[key]['new_gain_db']));text=ET.tostring(x,encoding='utf-8');payload[r['file']]=struct.pack('<II',0x21324356,len(text))+text+b'\0';after=ET.fromstring(text);assert before==after.attrib
  old=r['sha256'];r['previous_sha256s']=list(dict.fromkeys([old]+r.get('previous_sha256s',[])+[r.get('previous_sha256','')]))[:32];r['previous_sha256s']=[v for v in r['previous_sha256s'] if v];r['previous_sha256']=old;r['sha256']=hashlib.sha256(payload[r['file']]).hexdigest();applied.add(key)
 if changed:
  payload['Bank.json']=(json.dumps(manifest,indent=2)+'\n').encode();temporary=file.with_suffix('.sound-review.tmp')
  with zipfile.ZipFile(temporary,'w',zipfile.ZIP_DEFLATED,compresslevel=7) as z:
   for n,data in payload.items():z.writestr(infos[n],data)
  temporary.replace(file);sha=hashlib.sha256(file.read_bytes()).hexdigest();checksum=file.with_suffix('.zip.sha256');snapshot(checksum);checksum.write_text(sha+'  '+name+'\n');catalog['banks'][name]['sha256']=sha
  design=base/folder/('DESIGNS.json' if folder=='UserVoices093' else 'Designs.json')
  if design.exists():
   snapshot(design);doc=json.loads(design.read_text())
   for r in doc['presets']:
    key='Uuser_'+manifest['id']+'_'+r['id']
    if key in plan:r['settings']['presetReferenceGain']=plan[key]['new_gain_db']
   design.write_text(json.dumps(doc,indent=2)+'\n')
for key,row in plan.items():catalog['settings'][key]['presetReferenceGain']=row['new_gain_db']
assert applied==set(plan),(applied,set(plan));catalogue.write_text(json.dumps(catalog,indent=2)+'\n')
# Prove all physical preset values and embedded payloads retain parity except each planned gain.
for file in a.backup.rglob('*.zip'):
 current=base/file.relative_to(a.backup)
 with zipfile.ZipFile(file) as old,zipfile.ZipFile(current) as new:
  assert old.namelist()==new.namelist();manifest=json.loads(old.read('Bank.json'));byfile={r['file']:'Uuser_'+manifest['id']+'_'+r['id'] for r in manifest['presets']}
  for n in old.namelist():
   if n=='Bank.json':continue
   b=old.read(n);c=new.read(n);key=byfile.get(n)
   if key not in plan:assert b==c,(n,'unplanned edit');continue
   x=ET.fromstring(b[8:8+struct.unpack('<I',b[4:8])[0]]);y=ET.fromstring(c[8:8+struct.unpack('<I',c[4:8])[0]]);assert x.attrib==y.attrib
   before={r.get('id'):r.attrib for r in x.findall('PARAM')};after={r.get('id'):r.attrib for r in y.findall('PARAM')};assert set(before)==set(after)
   assert [id for id in before if before[id]!=after[id]]==['presetReferenceGain'];y.find("PARAM[@id='presetReferenceGain']").set('value',x.find("PARAM[@id='presetReferenceGain']").get('value'));assert ET.tostring(x)==ET.tostring(y);proof.append(key)
old=json.loads((a.backup/'TranceFactoryBank.json').read_text());new=json.loads(f.read_text())
for i,(x,y) in enumerate(zip(old['presets'],new['presets']),1001):
 key='F'+str(i)
 if key not in plan:assert x==y;continue
 assert [id for id in x['settings'] if x['settings'][id]!=y['settings'][id]]==['presetReferenceGain']
 y['settings']['presetReferenceGain']=x['settings']['presetReferenceGain'];y['design_hash']=x['design_hash'];assert x==y;proof.append(key)
assert set(proof)==set(plan)
report={'changed_presets':len(plan),'changes':'presetReferenceGain only','all_other_audio_parameters_and_embedded_assets_preserved':True,'all_ids_names_categories_and_macro_routes_preserved':True,'personal_edits':'Existing installed-bank previous-hash upgrade mechanism retained.','keys':sorted(plan)}
a.plan.with_name('SOURCE-PARITY.json').write_text(json.dumps(report,indent=2)+'\n');print('Baked and verified',len(plan),'static level corrections.')
