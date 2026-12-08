"""Check the shipping catalogue, state payloads and edited phrase structure."""
import collections,hashlib,json,struct,sys,xml.etree.ElementTree as ET,zipfile
from pathlib import Path
from build import INVENTORY,BASE,patch
root=Path(__file__).resolve().parents[2]
folder=root/'native-vst3/Presets/Factory400'
recipes=json.loads((folder/'Recipes.json').read_text())
expected={'Bass':75,'Leads':110,'Plucks':85,'Pads':60,'Stabs':30,'Instruments':25,'Arps':15}
assert len(recipes)==400 and len(set(r['name'] for r in recipes))==400
assert dict(collections.Counter(r['category'] for r in recipes))==expected
phrases=set();fingerprints=set();sample_maps=0
for row in recipes:
 values={**BASE,**row['settings']}
 for key,value in values.items():
  assert key in INVENTORY,key
  p=INVENTORY[key];assert p['minimum']-1e-5<=value<=p['maximum']+1e-5,(row['name'],key,value)
  if p['type'] in ('boolean','choice','integer'):assert abs(value-round(value))<1.e-6
 resource=row.get('factory_map') or (hashlib.sha256((root/row['sample_state']).read_bytes()).hexdigest() if row.get('sample_state') else None)
 if row.get('wavetable_file'):resource=[resource,hashlib.sha256((root/row['wavetable_file']).read_bytes()).hexdigest()]
 digest=hashlib.sha256(json.dumps([row['settings'],row['routes'],resource],sort_keys=True).encode()).hexdigest();assert digest not in fingerprints,row['name'];fingerprints.add(digest)
 if row['category']=='Bass':assert values['tranceArpEnabled']==0 and values['patternMode']==0
 if row['category']=='Arps':
  assert values['tranceArpEnabled']==1 and values.get('tranceArpCustom')==1
  phrase=tuple((values[f'stepPitch{i}'],values[f'stepOn{i}'],values[f'stepVelocity{i}']) for i in range(16));assert phrase not in phrases;phrases.add(phrase)
 if row.get('factory_map'):
  sample_maps+=1;assert values['source']==3
  if row['factory_map']!='Nylon':
   assert row['factory_map'].startswith('Refresh_')
   assert row['factory_map'] in {x['id'] for x in json.loads((root/'docs/preset-refresh/INSTRUMENTS.json').read_text())}
 for route in row['routes']:
  assert 0<=route['source']<=9 and route['target'] in INVENTORY
  if 3<=route['source']<=5 and route['target'] in ('gain','presetTrim','presetReferenceGain','ampSustain','osc1Gain','osc2Gain','sampleGain'):
   # A reconstructed per-note envelope may shape amplitude. Free-running
   # amplitude movement remains forbidden in steady factory voices.
   source=route['source']-3;mode='designerLfoMode' if source==0 else f'designerLfo{source+1}Mode'
   assert values.get(mode,0)==2,'Unintended amplitude LFO'
assert sum(r.get('factory_map')=='Nylon' for r in recipes)==3 and sample_maps>=4 and len(phrases)==15
assert sum(r['category']=='Arps' and 'Makina' in r['tags'] for r in recipes)==10
with zipfile.ZipFile(folder/'Infinity_Factory_400.zip') as bank:
 manifest=json.loads(bank.read('Bank.json'));assert len(manifest['presets'])==400
 with zipfile.ZipFile(root/'native-vst3/Tests/fixtures/Factory400_099.zip') as previous:
  history={r['id']:r['sha256'] for r in json.loads(previous.read('Bank.json'))['presets']}
 catalogue=json.loads((folder/'Catalogue.json').read_text())
 assert catalogue['bank_sha256']==hashlib.sha256((folder/'Infinity_Factory_400.zip').read_bytes()).hexdigest()
 assert catalogue['presets']==[{k:r[k] for k in ('id','name','category','sha256')} for r in manifest['presets']]
 categories=[r['category'] for r in manifest['presets']];blocks=[v for i,v in enumerate(categories) if not i or v!=categories[i-1]]
 assert blocks==list(expected),'Browser category sections are not contiguous'
 for r in manifest['presets']:
  raw=bank.read(r['file']);assert hashlib.sha256(raw).hexdigest()==r['sha256'];magic,length=struct.unpack('<II',raw[:8]);assert magic==0x21324356
  assert raw==patch(recipes[int(r['id'][1:])-1],True),'Shipping state differs from its authored recipe'
  xml=ET.fromstring(raw[8:8+length]);assert xml.tag=='PARAMETERS' and xml.get('presetDisplayName')==r['name']
  assert manifest['minimum_version']=='0.9.13' and xml.get('soundQualityRevision')=='1' and xml.get('expressionRevision')=='1'
  assert history[r['id']] in r.get('previous_sha256s',[]),'Released factory fingerprint missing'
print('Factory 400: counts, categories, names, parameter ranges, unique states/phrases, automatic assets, LFO amplitude safeguards and ZIP hashes passed.')
