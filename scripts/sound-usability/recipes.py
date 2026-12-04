"""Revise performance routes while preserving stable keys and existing sound sources.
Run once to generate the recipe, then bake.py; never overwrite personal libraries.
"""
import json,zipfile,struct,xml.etree.ElementTree as E
from pathlib import Path
root=Path(__file__).resolve().parents[2];base=root/'native-vst3/Presets'
catalog=json.loads((base/'Installed094.json').read_text());active=set(catalog['settings']);rows={}
factory=json.loads((base/'TranceFactoryBank.json').read_text())
for i,r in enumerate(factory['presets'],1001):
 k='F'+str(i)
 if k in active:rows[k]=(r['name'],r['category'],r['settings'])
for folder,name in [('Heritage200','SPACE_INFINITY_Heritage_200.zip'),('Lush20','SPACE_INFINITY_Lush_Trance_20.zip'),('UserVoices093','SPACE_INFINITY_Orbit_Voices.zip')]:
 with zipfile.ZipFile(base/folder/name) as z:
  m=json.loads(z.read('Bank.json'))
  for r in m['presets']:
   k='Uuser_'+m['id']+'_'+r['id']
   if k not in active:continue
   b=z.read(r['file']);x=E.fromstring(b[8:8+struct.unpack('<I',b[4:8])[0]])
   rows[k]=(r['name'],r['category'],{i.get('id'):float(i.get('value')) for i in x.findall('PARAM')})
assert set(rows)==active
recipes={}
for key,(name,category,s) in rows.items():
 c=category.lower();bass='bass' in c;acid='acid' in c;pad='pad' in c;pluck='pluck' in c or 'arp' in c or 'sequence' in c;keys='piano' in c or 'keys' in c;choir='choir' in c or 'voice' in c
 settings={'outputSafety':1};routes=[]
 # Space must remain useful even on a deliberately dry sound.
 if s.get('reverbEnabled',1)<.5:settings.update(reverbEnabled=1,reverb=0,fxOutput7=0)
 if s.get('delayEnabled',1)<.5:settings.update(delayEnabled=1,fxOutput1=0,**{('echoMix' if s.get('echoMode',0)>0 else 'delay'):0})
 sampled_bypass=s.get('source',0)>0 and s.get('routeA',1)<.5
 if sampled_bypass:
  # Preserve sample fidelity. Shape its upper/lower colour with flat-at-rest
  # shelves instead of routing the entire sample through an unwanted low-pass.
  if s.get('eqEnabled',0)<.5:
   settings['eqEnabled']=1
   for band in range(7):settings['eqMode'+str(band)]=0;settings['eq'+str(band)+'Gain']=0
  free=[b for b in range(7) if abs(settings.get('eq'+str(b)+'Gain',s.get('eq'+str(b)+'Gain',0)))<.0001 and settings.get('eqMode'+str(b),s.get('eqMode'+str(b),0))==0]
  tone_band=free[-1] if free else None;body_band=free[0] if len(free)>1 else None
  for band,mode,hz in [(tone_band,2,4500),(body_band,1,180)]:
   if band is not None:settings.update({f'eqMode{band}':mode,f'eq{band}Frequency':hz,f'eq{band}Gain':0,f'eq{band}Q':.7071})
 def route(source,target,amount):routes.append({'source':source,'target':target,'depth':round(amount,6)})
 # Tone opens the filter while retaining the envelope and note articulation.
 cutoff=s.get('cutoff',8000);destination=3500 if bass else 6000 if acid else 9500 if pad or choir or keys else 14000
 if sampled_bypass and tone_band is not None:route(0,f'eq{tone_band}Gain',4/36)
 else:route(0,'cutoff',max(.035,min(.75,(destination-cutoff)/15920)))
 if pluck:
  wet=s.get('reverb',0);delay='echoMix' if s.get('echoMode',0)>0 else 'delay'
  if s.get('reverbEnabled',1)>0 and wet>0:route(0,'reverb',-min(.12,wet*.45)/.8)
  if s.get('delayEnabled',1)>0 and s.get(delay,0)>0:route(0,delay,-min(.12,s[delay]*.35)/(1 if delay=='echoMix' else .8))
  route(0,'soundLife',.045);route(0,'osc2Width',.06)
 # Body adds harmonics, with a small trim counterweight. Bass gets a modest sub lift.
 if sampled_bypass and body_band is not None:route(2,f'eq{body_band}Gain',3/36)
 else:route(2,'filterInputDrive',.07 if keys or choir else .12 if pad else .18)
 route(2,'presetTrim',-.0125 if keys or choir else -.025)
 if bass and s.get('subEnabled',1)>.5:route(2,'subLevel',.07)
 if pad:route(2,'soundLife',.08)
 # Width changes spatial spread rather than detuning the fundamental.
 for slot in range(3):settings['macroRoute1'+('' if slot==0 else '_'+str(slot))]=0
 route(7,'osc1Width',.12 if bass else .25);route(7,'osc2Width',.18 if bass else .3)
 if s.get('source',0)>0 and s.get('sampleStereo',0)>0:route(7,'grainSpread',.12)
 # Space uses the current delay implementation and a bounded reverb increase.
 for slot in range(3):settings['macroRoute2'+('' if slot==0 else '_'+str(slot))]=0
 route(8,'reverb',.08 if bass or acid else .18)
 delay='echoMix' if s.get('echoMode',0)>0 else 'delay';route(8,delay,.06 if bass or acid else .12)
 recipes[key]={'name':name,'category':category,'signalFlowRevision':1,'settings':settings,'routes':routes,'macro_labels':['TONE','CONTOUR','BODY']}
(root/'scripts/sound-usability/Recipes.json').write_text(json.dumps(recipes,indent=2)+'\n')
print('Prepared',len(recipes),'preset-aware performance recipes')
