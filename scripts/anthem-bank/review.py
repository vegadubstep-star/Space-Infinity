"""Measure a complete native bank audit; never equate peak matching with loudness.

Reports can be split across workers. Original recording references are not read
or published by this tool. Native audio must be re-rendered after calibration.
"""
import argparse,collections,json,math
from pathlib import Path
TARGETS={'Bass':-22.5,'Leads':-21,'Pads':-22.5,'Plucks':-22,'Stabs':-22.5,'Instruments':-22,'Arps':-22}
RELEASE_TARGETS={'Bass':-19.5,'Leads':-19,'Pads':-20,'Plucks':-19.5,'Stabs':-20,'Instruments':-20,'Arps':-19.5}
def read_reports(paths):
 rows={}
 for path in paths:
  for row in json.loads(path.read_text()):
   if row['id'] in rows:raise ValueError(f"Repeated audit ID {row['id']}")
   rows[row['id']]=row
 return rows
def cosine(a,b):
 d=sum(x*y for x,y in zip(a,b));return d/max(1.e-30,math.sqrt(sum(x*x for x in a)*sum(y*y for y in b)))
def review(recipes,rows,targets=TARGETS,peak_priority=False,clean_peak_db=-.8):
 assert set(rows)==set(range(1,len(recipes)+1)),('Incomplete native audit',len(rows),len(recipes))
 result=[];pairs=[]
 for i,recipe in enumerate(recipes,1):
  row=rows[i];assert row['metrics']['key'].endswith(f'_A{i:03d}'),(i,row['metrics']['key'])
  metrics=row['metrics'];scenes=[v for v in metrics.values() if isinstance(v,dict) and 'peak' in v]
  peak=max(s['pre_safety_peak'] for s in scenes);tp=max(s['true_peak_4x'] for s in scenes)
  overshoot=max(max(1,s['true_peak_4x']/max(1.e-10,s['peak'])) for s in scenes)
  normal=metrics['normal'];target=targets[recipe['category']]
  # The simple-sub LEVEL assignment was added after the first survey. Reserve
  # its documented +3 dB maximum before the final native macro renders.
  macro_reserve=10**(3/20) if recipe['macro_labels'][0]=='LEVEL' and 'open_0' not in metrics and 'stress' not in metrics and not metrics.get('level_macro_tested',False) else 1
  ceiling=10**(clean_peak_db/20) if peak_priority else .89
  headroom=20*math.log10(ceiling/max(1.e-10,peak*overshoot*macro_reserve))
  gain=headroom if peak_priority else min(target-normal['lufs'],headroom)
  previous=recipe['settings'].get('presetReferenceGain',0)
  trim=recipe['settings'].get('presetTrim',0)
  if not peak_priority:gain=max(-48-previous,min(24-previous+max(0,12-trim),gain))
  first=normal.get('first_hit_rms',0);fourth=normal.get('fourth_hit_rms',0)
  repeated_ratio=fourth/max(first,1.e-12)
  result.append(dict(id=i,name=recipe['name'],category=recipe['category'],passed=row['passed'],scene_count=len(scenes),normal_lufs=normal['lufs'],max_true_peak=tp,max_pre_safety_peak=peak,reference_gain_delta_db=gain,predicted_normal_lufs=normal['lufs']+gain,predicted_peak=peak*overshoot*10**(gain/20),repeated_note_ratio=repeated_ratio,macro_loudness_span_db=(max(metrics[k]['lufs'] for k in ('open_0','open_50','open_100'))-min(metrics[k]['lufs'] for k in ('open_0','open_50','open_100'))) if 'open_0' in metrics else None))
 for i in range(len(recipes)):
  a=rows[i+1]['metrics']['normal']
  for j in range(i):
   if recipes[i]['category']!=recipes[j]['category']:continue
   b=rows[j+1]['metrics']['normal'];spectral=cosine(a['spectrum'],b['spectrum']);envelope=cosine(a['envelope'],b['envelope'])
   if spectral>.995 and envelope>.995:pairs.append(dict(a=j+1,b=i+1,names=[recipes[j]['name'],recipes[i]['name']],spectral_cosine=spectral,envelope_cosine=envelope,exact_audio=a['audio_left_sha256']==b['audio_left_sha256'] and a['audio_right_sha256']==b['audio_right_sha256']))
 return dict(preset_count=len(recipes),render_scenarios=sum(x['scene_count'] for x in result),categories=dict(collections.Counter(r['category'] for r in recipes)),native_failures=[r for r in result if not r['passed']],level_method='Maximum clean measured scene headroom' if peak_priority else 'Perceived loudness target bounded by headroom',clean_peak_ceiling_db=clean_peak_db if peak_priority else 20*math.log10(.89),similarity_candidates=sorted(pairs,key=lambda p:p['spectral_cosine']*p['envelope_cosine'],reverse=True),presets=result,notes='Similarity values flag objective review candidates, not a proof of perceptual identity. LUFS applies to specified reference performances. Re-render all edited states.')
def calibrate(recipes,report):
 for recipe,measured in zip(recipes,report['presets']):
  wanted=recipe['settings'].get('presetReferenceGain',0)+measured['reference_gain_delta_db'];extra=max(0,wanted-24)
  recipe['settings']['presetReferenceGain']=round(min(24,wanted),5)
  if extra:recipe['settings']['presetTrim']=round(recipe['settings'].get('presetTrim',0)+extra,5)
 return recipes
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('recipes',type=Path);p.add_argument('reports',nargs='+',type=Path);p.add_argument('--output',type=Path,required=True);p.add_argument('--calibrated',type=Path);p.add_argument('--release-levels',action='store_true',help='Use the refreshed, louder factory reference performances; retain the existing peak-headroom guard.');p.add_argument('--peak-priority',action='store_true',help='Maximise clean measured normal/chord/macro output instead of stopping at a lower LUFS target.');p.add_argument('--clean-peak-db',type=float,default=-.8);a=p.parse_args()
 recipes=json.loads(a.recipes.read_text());report=review(recipes,read_reports(a.reports),RELEASE_TARGETS if a.release_levels else TARGETS,a.peak_priority,a.clean_peak_db);a.output.write_text(json.dumps(report,indent=2)+'\n')
 if a.calibrated:a.calibrated.write_text(json.dumps(calibrate(recipes,report),indent=2)+'\n')
 print(report['preset_count'],'presets;',report['render_scenarios'],'renders;',len(report['native_failures']),'failures;',len(report['similarity_candidates']),'similarity candidates')
