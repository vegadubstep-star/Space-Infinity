"""Serialize reviewed original recipes as small, portable native states.
Private song/reference mapping is intentionally outside this source tree.
Usage: python scripts/anthem-bank/build.py RECIPES.json OUTPUT.zip
"""
from pathlib import Path
import argparse,copy,gzip,hashlib,json,struct,tempfile,xml.etree.ElementTree as ET,zipfile
ROOT=Path(__file__).resolve().parents[2]
def juce_base64(data):
 alphabet='.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+'
 return str(len(data))+'.'+''.join(alphabet[(int.from_bytes(data[i//8:i//8+2],'little')>>(i%8))&63] for i in range(0,len(data)*8,6))
INVENTORY={r['id']:r for r in json.loads(gzip.decompress((ROOT/'docs/precision-performance/Parameter-Inventory.json.gz').read_bytes()))['parameters']}
BASE=dict(source=0,osc1Enabled=1,osc2Enabled=0,voiceMode=0,manualUnison=1,modernUnison=1,independentWTPos=1,cleanVCO=1,osc1Unison=1,osc2Unison=1,osc1PhaseReset=0,osc2PhaseReset=0,osc1Rand=1,osc2Rand=1,osc1Gain=0,osc2Gain=-12,osc1Blend=.75,osc2Blend=.75,osc1Detune=.12,osc2Detune=.08,osc1Width=.45,osc2Width=.55,ampTimed=1,ampLong=0,attack=.0015,ampHold=0,ampDecay=.35,ampSustain=.8,release=.12,ampVelocity=.25,filterAttack=.001,filterHold=0,filterDecay=.25,filterSustain=0,filterRelease=.1,filterEnvAmount=0,cutoff=12000,res=.12,filterMode=0,characterFilterMode=0,routeA=1,routeB=1,routeSub=0,routeNoise=1,filterInputDrive=0,drive=0,noiseLevel=0,subLevel=0,subEnabled=0,oscMelt=0,analogueUpgrade=1,analogueLabEnabled=1,analogueLabRange=1,analogueCharacter=.06,labWarmth=.12,labMovement=.04,labVariation=.08,stereoFilterUpgrade=1,soundLife=.04,declickEnabled=1,vibratoEnabled=0,lfodepth=0,motionDepth=0,designerLfo1Enabled=0,designerLfo2Enabled=0,designerLfo3Enabled=0,compEnabled=0,compMode=1,delayEnabled=0,reverbEnabled=0,chorusEnabled=0,flangerEnabled=0,phaserEnabled=0,eqEnabled=0,convolverEnabled=0,distEnabled=0,distHQ=1,distHot=1,distInput=0,distMix=.5,distTone=12000,gateEnabled=0,pumpEnabled=0,tranceArpEnabled=0,patternMode=0,outputSafety=1,gain=.65,presetReferenceGain=0,presetTrim=0,levelMatch=1,macro0=0,macro1=0,macro2=0,freeMacro0=0,freeMacro1=0,freeMacro2=0,sampleLoop=0,sampleStart=0,sampleEnd=1,sampleLoopFade=20,sampleStereo=1,sampleFidelity=1,sampleOscEnabled=0,sampleCloudMix=0,sampleSmear=0,sampleGain=0,sampleOctave=0,grainOctave=0,pitchBend=0,pitchEnvAmount=0,pitchUpLimit=2,pitchDownLimit=2,midiBendRange=2)
BASE.update({k:0 for k in INVENTORY if k.startswith('macroRoute')})
def route_prefix(source):return 'ampFlex' if source==9 else ('freeMacro' if source<3 else 'lfoFlex' if source<6 else 'performanceFlex')
def route_index(source):return '' if source==9 else str(source if source<3 else source-3 if source<6 else source-6)
def patch(row,factory_resources=False):
 values={**BASE,**row['settings']};x=ET.Element('PARAMETERS',signalFlowRevision='1',soundQualityRevision=str(row.get('sound_quality_revision',0)),presetDisplayName=row['name'],creator=row.get('creator','Orbital Trance'),tags=row['tags'],factoryDescription=row.get('description',''))
 if 'expression_revision' in row:x.set('expressionRevision',str(row['expression_revision']))
 if 'circuit_voicing_revision' in row:x.set('circuitVoicingRevision',str(row['circuit_voicing_revision']))
 if row.get('fx_order') is not None:
  assert sorted(row['fx_order'])==list(range(9)), 'FX order must contain every native stage once'
  x.set('presetFxOrder',','.join(map(str,row['fx_order'])))
 if row.get('factory_map'):
  assert factory_resources and (row['factory_map']=='Nylon' or row['factory_map'].startswith('Refresh_')),'Factory map requires --factory-resources'
  x.set('factorySampleMap',row['factory_map']);x.set('sampleName',row.get('sample_name','Infinity Nylon Guitar'))
 elif row.get('sample_state'):
  data=(ROOT/row['sample_state']).read_bytes();magic,length=struct.unpack('<II',data[:8])
  assert magic==0x21324356 and length<=len(data)-8 and length<100*1024*1024,'Invalid native sample state'
  sample=ET.fromstring(data[8:8+length]);assert sample.tag=='PARAMETERS' and values['source'] in (3,4)
  for key in ('sampleName','sampleWav'):
   if key in sample.attrib:x.set(key,sample.get(key))
  mapped=sample.find('SAMPLE_MAP')
  if mapped is not None:x.append(copy.deepcopy(mapped))
  assert mapped is not None or x.get('sampleWav'),'Sample state contains no recordings'
 if row.get('wavetable_file'):
  path=ROOT/row['wavetable_file'];data=path.read_bytes();assert len(data)==64*512*4
  x.set('tableFrames','64');x.set('tableData',juce_base64(data))
 if values.get('tranceArpCustom',0)>.5:
  patterns=json.loads((ROOT/'docs/trance-arp/AUTHORED-PATTERNS.json').read_text());gates=row.get('arp_note_gates',patterns[int(values.get('tranceArpPreset',0))]['gates'])
  assert len(gates)==16 and all(0<float(value)<=32 for value in gates)
  for step,value in enumerate(gates):x.set('arpStepGate'+str(step),format(value,'.9g'))
 for i,name in enumerate(row['macro_labels']):x.set('macroLabel'+str(i),name)
 slots={}
 for route in row['routes']:
  source=route['source'];slot=slots.get(source,0);assert slot<16;slots[source]=slot+1;prefix=route_prefix(source);index=route_index(source)
  assert route['target'] in INVENTORY,route
  x.set(prefix+'Target'+index+'_'+str(slot),route['target']);values[prefix+'Depth'+index+'_'+str(slot)]=route['depth']
  if source in (3,4,5,9) and 'bipolar' in route:
   values[prefix+'Polarity'+index+'_'+str(slot)]=int(route['bipolar'])
 for k,v in sorted(values.items()):
  assert k in INVENTORY,(row['name'],k)
  spec=INVENTORY[k];assert spec['minimum']-1e-5<=v<=spec['maximum']+1e-5,(row['name'],k,v,spec)
  if spec['type'] in ('boolean','choice','integer'):assert abs(v-round(v))<1e-6,(row['name'],k,v)
  ET.SubElement(x,'PARAM',id=k,value=format(v,'.9g'))
 raw=ET.tostring(x,encoding='utf-8');return struct.pack('<II',0x21324356,len(raw))+raw+b'\0'
def build(rows,out,factory_resources=False,previous_bank=None,bank_id='anthem400',bank_name='INFINITY Factory 400'):
 names=set();fingerprints=set();manifest=[];out.parent.mkdir(parents=True,exist_ok=True)
 previous={}
 if previous_bank:
  with zipfile.ZipFile(previous_bank) as source:
   for entry in json.loads(source.read('Bank.json'))['presets']:
    previous[entry['id']]=list(dict.fromkeys([entry['sha256']]+entry.get('previous_sha256s',[])+([entry['previous_sha256']] if entry.get('previous_sha256') else [])))
 with tempfile.TemporaryDirectory(prefix='.infinity-bank-',dir=out.parent) as pending:
  candidate=Path(pending)/'bank.zip'
  with zipfile.ZipFile(candidate,'w',zipfile.ZIP_DEFLATED,compresslevel=7) as z:
   for index,row in enumerate(rows,1):
    assert row['name'] not in names;names.add(row['name']);data=patch(row,factory_resources)
    sample_hash=row.get('factory_map') or (hashlib.sha256((ROOT/row['sample_state']).read_bytes()).hexdigest() if row.get('sample_state') else None)
    if row.get('wavetable_file'):sample_hash=[sample_hash,hashlib.sha256((ROOT/row['wavetable_file']).read_bytes()).hexdigest()]
    fingerprint=hashlib.sha256(json.dumps([row['settings'],row['routes'],sample_hash],sort_keys=True).encode()).hexdigest();assert fingerprint not in fingerprints,('Identical authored recipe',row['name']);fingerprints.add(fingerprint)
    name=f"Presets/{row['category']}/A{index:03d}.sipreset";z.writestr(name,data)
    manifest.append(dict(id=f'A{index:03d}',name=row['name'],category=row['category'],creator=row.get('creator','Orbital Trance'),tags=row['tags'],file=name,sha256=hashlib.sha256(data).hexdigest()))
    if f'A{index:03d}' in previous:manifest[-1]['previous_sha256s']=previous[f'A{index:03d}']
   if factory_resources:
    order={name:i for i,name in enumerate(('Bass','Leads','Plucks','Pads','Stabs','Piano & Keys','Instruments','Arps'))}
    manifest.sort(key=lambda row:order[row['category']])
   minimum='0.9.12' if any(row.get('factory_map','').startswith('Refresh_') for row in rows) else '0.9.10' if any(row.get('sound_quality_revision',0)>0 for row in rows) else '0.9.9' if factory_resources else '0.9.8'
   if any(r.get('expression_revision',0) or any(r['settings'].get(k,0) for k in ('sampleSemitone','grainSemitone','noiseAttackType','noisePitch')) or any(r['settings'].get('lfoBendRange'+str(i),1)!=1 for i in range(3)) for r in rows):minimum='0.9.13'
   if any(r.get('circuit_voicing_revision',0) for r in rows):minimum='0.9.14'
   z.writestr('Bank.json',json.dumps(dict(format='SPACE_INFINITY_BANK_V2',minimum_version=minimum,id=bank_id,name=bank_name,presets=manifest),indent=2)+'\n')
  candidate.replace(out)
 print(f'Wrote {len(rows)} distinct authored recipes to {out} ({out.stat().st_size} bytes)')
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('recipes',type=Path);p.add_argument('output',type=Path);p.add_argument('--factory-resources',action='store_true');p.add_argument('--previous-bank',type=Path);a=p.parse_args();build(json.loads(a.recipes.read_text()),a.output,a.factory_resources,a.previous_bank)
