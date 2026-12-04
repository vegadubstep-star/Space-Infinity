"""Reproducible factory-only refinements against the verified pre-pass bank.
No user library or original sample PCM is modified. Run before calibrating/baking.
"""
import json,subprocess,gzip
from pathlib import Path
root=Path(__file__).resolve().parents[2]
baseline='fa4d553'
def original(path):return subprocess.check_output(['git','show',baseline+':'+path],cwd=root)
recipes=json.loads(original('scripts/sound-usability/Recipes.json'))
rows={r['key']:r for r in json.loads(gzip.decompress(original('docs/sound-usability/NATIVE_MEASUREMENTS.json.gz')))['presets']}
# Specific voicing changes follow measured low/body energy, retaining each source/warp.
voicing={
 'F1045':{'subEnabled':1,'subWave':1,'subOctave':0,'subLevel':.055,'routeSub':0},
 'Uuser_heritage200_H143':{'mix':.22,'osc2Gain':-1.5},
 'Uuser_heritage200_H144':{'osc2Enabled':1,'osc2Wave':3,'osc2Octave':0,'osc2Gain':-2,'mix':.13,'osc2Unison':1},
 'Uuser_heritage200_H145':{'osc2Enabled':1,'osc2Wave':4,'osc2Octave':-1,'osc2Gain':-1,'mix':.105,'osc2Unison':1},
 'Uuser_heritage200_H158':{'subOctave':-1,'subLevel':.32,'echoMix':.13},
 'Uuser_orbitvoices093_O021':{'sampleOscEnabled':1,'osc2Enabled':1,'osc2Wave':4,'osc2Octave':0,'osc2Gain':-20,'osc2Unison':1,'osc2Width':0},
 'Uuser_orbitvoices093_O031':{'sampleOscEnabled':1,'osc2Enabled':1,'osc2Wave':3,'osc2Octave':-1,'osc2Gain':-23,'osc2Unison':1,'osc2Width':0},
 'Uuser_orbitvoices093_O041':{'sampleOscEnabled':1,'osc2Enabled':0,'subEnabled':1,'subWave':0,'subLevel':.14,'subOctave':-1,'routeSub':0},
}
for key,r in recipes.items():
 s=rows[key]['settings'];c=r['category'].lower();bass='bass' in c or 'acid' in c;lead='lead' in c;pluck='pluck' in c or 'arp' in c or 'sequence' in c;pad='pad' in c
 if key in voicing:r['settings'].update(voicing[key])
 if bass or lead:r['settings'].update(delayWetLowFreq=220,delayWetLowGain=-4 if bass else -2.5,reverbWetLowFreq=220,reverbWetLowGain=-6 if bass else -3)
 # Protect oscillator tuning, drive range and output gain at the Energy extreme.
 for slot in range(3):
  route='macroRoute0'+('' if slot==0 else '_'+str(slot));depth='macroDepth0'+('' if slot==0 else '_'+str(slot));t=int(s.get(route,0));maximum={14:.08,5:.25,2:.20}.get(t)
  if maximum is not None:r['settings'][depth]=max(-maximum,min(maximum,s.get(depth,0)))
 sampled=s.get('source',0)>0 and s.get('routeA',1)<.5
 r['macro_labels'][0]='BRIGHT' if sampled else 'OPEN' if pluck or lead or pad else 'TONE'
 r['routes']=[route for route in r['routes'] if route['source']!=1]
 # A previously blank free macro gets a deliberate articulation purpose.
 if pluck or lead:
  r['macro_labels'][1]='HOLD'
  r['routes'] += [{'source':1,'target':'ampSustain','depth':.30 if lead else .48},{'source':1,'target':'ampDecay','depth':.035},{'source':1,'target':'release','depth':.14 if s.get('ampSustain',0)>.85 else .08}]
 elif bass:
  r['macro_labels'][1]='SNAP'
  r['routes'] += ([{'source':1,'target':'ampDecay','depth':-.015},{'source':1,'target':'ampSustain','depth':-.10},{'source':1,'target':'release','depth':-.005}] if sampled else [{'source':1,'target':'filterDecay','depth':-.015},{'source':1,'target':'filterEnvAmount','depth':.045}])
 elif pad:
  r['macro_labels'][1]='SWELL'
  r['routes'] += [{'source':1,'target':'attack','depth':.15},{'source':1,'target':'release','depth':.08}]
 else:
  r['macro_labels'][1]='TAIL'
  r['routes'] += [{'source':1,'target':'release','depth':.045}]
 if s.get('source',0)>0:
  if s.get('chorusEnabled',0)<.5:r['settings'].update(chorusEnabled=1,chorus=0,chorusEngine=1,dimensionMode=0,fxOutput4=0)
  r['routes'].append({'source':7,'target':'chorus','depth':.07 if bass else .12})
 for route in r['routes']:
  if route['source']==8:route['depth']=(.08 if bass else .20 if pad else .12 if lead else .16) if route['target']=='reverb' else (.04 if bass else .08 if lead else .10)
  if pluck and route['source']==0 and route['target'] in ('reverb','echoMix','delay'):
   raw=s.get(route['target'],0);route['depth']=-raw*(.65 if route['target']=='reverb' else .55)/(.8 if route['target']!='echoMix' else 1)
 # Open compensation is measured in the native macro scenes before final bake.
 if pluck and not sampled:r['routes'].append({'source':0,'target':'presetTrim','depth':-.025})
 r['description']='Studio workflow: '+r['macro_labels'][0]+' shapes colour; '+r['macro_labels'][1]+' changes articulation; BODY adds weight; SPACE adds controlled ambience.'
(root/'scripts/sound-usability/Recipes.json').write_text(json.dumps(recipes,indent=2)+'\n')
report={'baseline_commit':baseline,'presets':len(recipes),'explicit_voicing_refinements':{k:{'name':rows[k]['name'],'before_low_energy':sum(rows[k]['phrase']['band_energy_ratios'][:2]),'before_low_mid_energy':rows[k]['phrase']['band_energy_ratios'][2],'settings':v} for k,v in voicing.items()},'changes':'Factory recipes only; sample PCM, source identities, oscillator warp tables and user edits preserved. Measurements are diagnostics; listening judgement is not claimed by this script.'}
(root/'docs/studio-workflow/REFINEMENTS.json').write_text(json.dumps(report,indent=2)+'\n')
print('Prepared',len(recipes),'preset-aware macro recipes and',len(voicing),'specific voicing refinements')
