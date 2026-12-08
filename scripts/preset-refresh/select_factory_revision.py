"""Prepare a reviewed-source factory shortlist; shipping awaits full-FX audits.

The similarity screen guides selection, not a claim of human listening or an
identical third-party engine. Missing-asset previews and ambiguous captures are
excluded, while unsupported source features remain in the private origin ledger.
"""
from pathlib import Path
import argparse,copy,collections,json,hashlib
import numpy as np
from reconstruct_uploads import ROOT
from performance_routes import author

QUOTAS={'Bass':80,'Leads':105,'Plucks':85,'Pads':60,'Stabs':30,'Instruments':25,'Arps':15}
SCENES=('dry','body','bright')
def read(path):return json.loads(path.read_text())
def main():
 p=argparse.ArgumentParser();p.add_argument('work',type=Path);p.add_argument('--output',default='factory-shortlist');p.add_argument('--keep-slots-from',type=Path);p.add_argument('--stricter',action='store_true');a=p.parse_args();w=a.work;out=w/a.output;out.mkdir(exist_ok=True);previous=read(a.keep_slots_from/'ORIGINS_PRIVATE.json') if a.keep_slots_from else [];previous_by_key={(r['source_group'],r['source_id']):r for r in previous}
 if a.stricter:QUOTAS.update(Bass=75,Leads=110)
 pool=[]
 def add(group,rows,reports,ledger=None):
  audio={r['id']:r for r in reports}
  for i,row in enumerate(rows,1):
   report=audio.get(i)
   if not report or not report['passed']:continue
   record=ledger[i-1] if ledger else None
   if group=='serum1' and not (record['resource_complete'] and record['all_routes_supported']):continue
   if group=='ms20' and record['stages']['patch_panel']['cables']:continue
   if group in ('capture','raw-rave') and record['audio_analysis']['limitations']:continue
   pool.append(dict(group=group,id=i,row=copy.deepcopy(row),report=report,origin=record or {'name':row['name'],'description':row.get('description','')}))
 originals=read(w/'original-0/collection-curation_1.json')+read(w/'original-1/collection-curation_201.json')
 add('factory',read(ROOT/'native-vst3/Presets/Factory400/Recipes.json'),originals)
 for group,version in [('serum1','v4'),('ms20','v3'),('capture','v1'),('raw-rave','v1')]:
  directory=w/(group+'-candidates');bank=directory/'Candidates.zip';audio=w/(group+'-audio-'+version)
  assert read(audio/'INPUT.json')['bank_sha256']==hashlib.sha256(bank.read_bytes()).hexdigest(),group
  add(group,read(directory/'Recipes.json'),read(audio/'collection-curation_1.json'),read(directory/('CAPTURE_LEDGER_PRIVATE.json' if group in ('capture','raw-rave') else 'CONVERSION_LEDGER_PRIVATE.json')))
 def vectors(scene,field):
  x=np.asarray([r['report']['metrics'][scene][field] for r in pool],dtype=float);return x/np.maximum(1e-30,np.linalg.norm(x,axis=1))[:,None]
 sims={scene:vectors(scene,'spectrum')@vectors(scene,'spectrum').T for scene in SCENES};e=vectors('dry','envelope');envelope=e@e.T
 score=.4*sims['dry']+.25*sims['body']+.35*sims['bright'];distance=.8*(1-score)+.2*(1-envelope)
 # Begin with fully supported uploaded patches, preserving genuinely different
 # source sounds before filling remaining slots by musical-role diversity.
 selected=[];counts=collections.Counter();excluded=[]
 def strict_duplicate(i,j):
  # A dry oscillator comparison deliberately disables the arp. Distinct,
  # explicitly edited phrases must not be discarded as identical presets
  # solely because they share a useful underlying instrument voice.
  if pool[i]['row']['category']=='Arps' or pool[j]['row']['category']=='Arps':
   def phrase(row):return tuple(row['settings'].get(f'step{field}{step}') for step in range(16) for field in ('Pitch','On','Velocity'))
   if pool[i]['row']['category']!=pool[j]['row']['category'] or phrase(pool[i]['row'])!=phrase(pool[j]['row']):return False
  if a.stricter:return score[i,j]>.985 and min(sims['dry'][i,j],sims['body'][i,j])>.98 and sims['bright'][i,j]>.99 and envelope[i,j]>.995
  return score[i,j]>.997 and min(sims['dry'][i,j],sims['body'][i,j])>.996 and sims['bright'][i,j]>.998 and envelope[i,j]>.995
 for group in ('serum1','raw-rave','capture','ms20'):
  candidates=[i for i,r in enumerate(pool) if r['group']==group]
  while candidates:
   i=max(candidates,key=lambda i: min((distance[i,j] for j in selected),default=1))
   candidates.remove(i);cat=pool[i]['row']['category']
   if counts[cat]>=QUOTAS[cat]:continue
   matches=[j for j in selected if strict_duplicate(i,j)]
   if matches:excluded.append({'group':group,'id':pool[i]['id'],'reason':'Very high spectral and envelope similarity','to':[(pool[j]['group'],pool[j]['id']) for j in matches]});continue
   selected.append(i);counts[cat]+=1
 remaining={i for i,r in enumerate(pool) if i not in selected}
 while sum(counts.values())<400:
  available=[i for i in remaining if counts[pool[i]['row']['category']]<QUOTAS[pool[i]['row']['category']] and not any(strict_duplicate(i,j) for j in selected)]
  if not available:raise RuntimeError(f'Cannot fill balanced 400 without screened duplicates: {dict(counts)}')
  i=max(available,key=lambda i:min((distance[i,j] for j in selected if pool[j]['row']['category']==pool[i]['row']['category']),default=1))
  selected.append(i);counts[pool[i]['row']['category']]+=1;remaining.remove(i)
 selected.sort(key=lambda i:(list(QUOTAS).index(pool[i]['row']['category']),pool[i]['group']!='factory',pool[i]['id']))
 if previous:
  slots=[None]*400;pending=[]
  for i in selected:
   key=(pool[i]['group'],pool[i]['id']);old=previous_by_key.get(key)
   if old:slots[old['slot']-1]=i
   else:pending.append(i)
  for i in pending:
   at=next((n for n,value in enumerate(slots) if value is None and previous[n]['category']==pool[i]['row']['category']),None)
   if at is None:at=next(n for n,value in enumerate(slots) if value is None)
   slots[at]=i
  assert None not in slots;selected=slots
 rows=[];origins=[];names=set();reserved={pool[i]['row']['name'] for i in selected if pool[i]['group']=='factory'}|{r['name'] for r in previous};adjectives=['Astral','Copper','Prism','Solar','Amber','Lunar','Chrome','Radiant','Velvet','Arctic','Electric','Crystal','Midnight','Silver','Golden','Ember','Ivory','Ultraviolet','Polar','Cobalt'];nouns=['Circuit','Horizon','Motion','Signal','Pulse','Arc','Current','Orbit','Thread','Bloom','Impact','Drift','Echo','Flame','Skyline','Flight','Spring','Light','Contour','Bridge']
 for slot,i in enumerate(selected,1):
  item=pool[i];row=item['row'];s=row['settings'];old_name=row['name']
  if item['group']!='factory' and (item['group'],item['id']) in previous_by_key:row['name']=previous_by_key[item['group'],item['id']]['name']
  elif item['group']!='factory':
   for serial in range(400):
    name=adjectives[(item['id']+serial)%len(adjectives)]+' '+nouns[(item['id']//len(adjectives)+serial)%len(nouns)]
    if name not in names and name not in reserved:break
   row['name']=name
  assert row['name'] not in names;names.add(row['name'])
  # Make current front-panel expression useful while retaining the old
  # full-velocity cutoff wherever its public range can represent that tone.
  depth=s.get('filterVelocity',0);base=s.get('cutoff',12000);requested=base*2**(.5*depth);s['cutoff']=min(16000,requested);row['expression_revision']=1
  for key,power in [('labWarmth',1.8),('labMovement',1.5),('labVariation',1.6)]:
   if key in s:s[key]=1-(1-s[key])**(1/power)
  if row['category']=='Pads':
   s['ampLong']=0;s['release']=min(.65,s.get('release',.12))
   # Smooth stereo motion comes from independent phases and modest unison.
   # Cap pad stacks at eight oscillator reads per note before 4x processing.
   for osc in (1,2):s[f'osc{osc}Stack']=0
   while s.get('osc1Unison',1)+s.get('osc2Unison',1)>8:
    key='osc1Unison' if s.get('osc1Unison',1)>=s.get('osc2Unison',1) else 'osc2Unison';s[key]-=1
  author(row)
  # Deliberate ambience at the starting position, not a dry patch that only
  # acquires effects when the customer discovers a macro. Bass returns stay
  # restrained and filtered so the fundamental remains centred and clear.
  verb,echo={'Bass':(.025,.035),'Leads':(.14,.18),'Plucks':(.18,.22),'Pads':(.23,.12),'Stabs':(.11,.10),'Instruments':(.12,.10),'Arps':(.10,.16)}[row['category']]
  s['reverb']=max(verb,s.get('reverb',0));s['echoMix']=max(echo,s.get('echoMix',0))
  s['reverbWetLowGain']=min(-9,s.get('reverbWetLowGain',0));s['delayWetLowGain']=min(-9,s.get('delayWetLowGain',0))
  if row['category'] in ('Leads','Plucks'):
   for source,label in enumerate(row['macro_labels']):
    if label=='OPEN':
     for target,depth in [('reverb',-.35*s['reverb']),('echoMix',-.45*s['echoMix'])]:
      route=next((r for r in row['routes'] if r['source']==source and r['target']==target),None)
      if route is None:row['routes'].append(dict(source=source,target=target,depth=depth))
      else:route['depth']=min(route['depth'],depth)
  # A small number of deliberately percussive sounds use the new original
  # attacks; sustained pads and clean instruments do not inherit them.
  if row['category'] in ('Bass','Stabs','Plucks') and item['group']=='factory' and s.get('noiseLevel',0)<.04 and slot%13==0 and not s.get('source',0):
   s.update(noiseAttackType=1+(slot//13)%5,noisePitch=(-12 if row['category']=='Bass' else 0),noiseMode=2,noiseLevel=max(.055,s.get('noiseLevel',0)))
  # Keep SPACE useful on dry sounds. The helper enables real delay/reverb
  # returns at zero initial wet where preserving an original dry tone matters.
  rows.append(row);origins.append(dict(slot=slot,name=row['name'],category=row['category'],source_group=item['group'],source_id=item['id'],previous_native_name=old_name,source=item['origin'],velocity_cutoff_was_range_limited=requested>16000,release_cpu_budget='normal release, maximum eight pad oscillator reads' if row['category']=='Pads' else None))
 (out/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');(out/'ORIGINS_PRIVATE.json').write_text(json.dumps(origins,indent=2)+'\n')
 (out/'SELECTION_STATUS.json').write_text(json.dumps(dict(status='Shortlist only: full-FX levels, controls, stress and Windows installer pending',count=len(rows),categories=dict(counts),sources=dict(collections.Counter(pool[i]['group'] for i in selected)),screened_eligible=len(pool),screened_duplicate_candidates=excluded),indent=2)+'\n')
 print('Prepared',len(rows),'shortlisted sounds;',dict(counts),'sources',dict(collections.Counter(pool[i]['group'] for i in selected)))
if __name__=='__main__':main()
