"""Prove bank identities and embedded source data survived the recipe-only update."""
import hashlib,io,json,struct,subprocess,zipfile,xml.etree.ElementTree as ET
from pathlib import Path
root=Path(__file__).resolve().parents[2];baseline='fa4d553';banks={}
def original(path):return subprocess.check_output(['git','show',baseline+':'+path],cwd=root)
def xml(data):return ET.fromstring(data[8:8+struct.unpack('<I',data[4:8])[0]])
for folder,name in [('Heritage200','SPACE_INFINITY_Heritage_200.zip'),('Lush20','SPACE_INFINITY_Lush_Trance_20.zip'),('UserVoices093','SPACE_INFINITY_Orbit_Voices.zip')]:
 path='native-vst3/Presets/'+folder+'/'+name
 with zipfile.ZipFile(io.BytesIO(original(path))) as before,zipfile.ZipFile(root/path) as after:
  old=json.loads(before.read('Bank.json'));new=json.loads(after.read('Bank.json'))
  assert old['id']==new['id'];assert [(r['id'],r['name']) for r in old['presets']]==[(r['id'],r['name']) for r in new['presets']]
  for a,b in zip(old['presets'],new['presets']):
   x=xml(before.read(a['file']));y=xml(after.read(b['file']))
   for key in ('sampleWav','tableData','tableFrames','impulseWav','spaceStackRack'):assert x.get(key)==y.get(key),(name,a['id'],key)
  banks[name]={'presets_checked':len(new['presets']),'embedded_assets_identical':True}
assert not subprocess.check_output(['git','diff','--name-only',baseline,'--','native-vst3/Samples'],cwd=root).strip()
factory='native-vst3/Presets/TranceFactoryBank.json';old=json.loads(original(factory));new=json.loads((root/factory).read_text())
assert [(x['id'],x['name'],x['category']) for x in old['presets']]==[(x['id'],x['name'],x['category']) for x in new['presets']]
report={'baseline_commit':baseline,'banks':banks,'source_assets_preserved':True,'factory_names_and_keys_preserved':True,'native_factory_definitions_checked':len(new['presets']),'shared_sample_files_changed':False}
(root/'docs/studio-workflow/ASSET_PRESERVATION.json').write_text(json.dumps(report,indent=2)+'\n');print('Preserved all embedded sample/table/IR/rack bytes, bank keys/names and shared samples')
