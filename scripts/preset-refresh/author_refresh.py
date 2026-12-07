"""Replace repeated factory colours using reviewed user designs and recordings.

Preserves all 400 stable IDs, category counts and released hashes. Owner edits
are protected by the bank installer's fingerprint history. Level calibration
and final native render are separate mandatory steps after authoring.
"""
from pathlib import Path
import argparse, collections, copy, hashlib, json, math
import numpy as np

ROOT=Path(__file__).resolve().parents[2]
FOLDER=ROOT/'native-vst3/Presets/Factory400'

def cosine(a,b):
    a=np.array(a);b=np.array(b);return float(np.dot(a,b)/max(1e-30,np.linalg.norm(a)*np.linalg.norm(b)))

def measured_duplicates(rows,report):
    # Compare both normal and fully open macro/chord scenes. Two quiet closed
    # filters alone are not enough evidence to discard distinct lead voices.
    result=[];by={r['id']:r for r in report}
    for i,a in enumerate(rows,1):
        for j in range(i+1,len(rows)+1):
            if a['category']!=rows[j-1]['category']:continue
            x,y=by[i]['metrics'],by[j]['metrics'];scores=[]
            for scene in ('normal','stress'):
                s,t=x[scene],y[scene];scores.extend([cosine(s['spectrum'],t['spectrum']),cosine(s['envelope'],t['envelope'])])
            if min(scores)>.992:result.append(dict(keep=i,omit=j,minimum_similarity=min(scores)))
    return result

def farthest(instruments,analysis,count):
    metrics={(r['kind'],r['name']):r for r in analysis['audio']};pool=[]
    for instrument in instruments:
        if instrument['kind'] not in ('lead','jp-lead'):continue
        zone=min(instrument['zones'],key=lambda z:abs(z['root']-60));m=metrics[instrument['kind'],zone['source']]
        # Frequency-align comparison spectra to C4 before comparing single
        # recordings captured in different registers.
        bins_per_octave=96/math.log2(20000/30);shift=(60-zone['root'])/12*bins_per_octave
        f=np.interp(np.arange(96)-shift,np.arange(96),m['spectrum'],left=0,right=0);f/=max(1e-30,np.linalg.norm(f))
        pool.append((instrument,f,np.array(m['envelope'])/max(1e-30,np.linalg.norm(m['envelope']))))
    selected=[]
    while pool and len(selected)<count:
        best=max(range(len(pool)),key=lambda i:1 if not selected else min(1-(.8*float(np.dot(pool[i][1],x[1]))+.2*float(np.dot(pool[i][2],x[2]))) for x in selected))
        selected.append(pool.pop(best))
    return [x[0] for x in selected]

def sampled(instrument,category,variant=0):
    s=dict(source=3,sampleRoot=60,sampleLoop=int(category=='Pads'),sampleLoopFade=35 if category=='Pads' else 15,sampleStart=0,sampleEnd=1,sampleFidelity=1,sampleStereo=1,sampleGain=0,sampleOscEnabled=0,osc2Enabled=0,mix=0,ampLong=0,ampTimed=1,attack=.0015,ampDecay=.65,ampSustain=.8,release=.10,cutoff=12000,res=.10,routeA=1,filterEnvAmount=0,ampVelocity=.15,filterVelocity=.1,analogueCharacter=.025,soundLife=.01,presetReferenceGain=0,presetTrim=0,outputSafety=1,gain=.65)
    if category=='Leads':s.update(ampDecay=.35,ampSustain=.85,release=.11,cutoff=10400,sampleLoop=1)
    if category in ('Plucks','Stabs'):s.update(ampDecay=.24 if category=='Stabs' else .48,ampSustain=.08,release=.065,cutoff=3000+variant%4*900,filterEnvAmount=1.2,filterDecay=.16,filterSustain=0)
    if category=='Pads':s.update(attack=.28,ampDecay=1.4,ampSustain=.95,release=.68,sampleLoop=1,cutoff=6500,filterEnvAmount=.2)
    if instrument['kind']=='piano':s.update(ampDecay=2.8,ampSustain=.03,release=.16,cutoff=14500,ampVelocity=.45)
    if instrument['kind']=='choir':s.update(attack=.004 if category=='Stabs' else .08,ampDecay=.30 if category=='Stabs' else 1.4,ampSustain=.10 if category=='Stabs' else .85,release=.09 if category=='Stabs' else .50,cutoff=8500,soundLife=0,analogueCharacter=.01)
    wet=.10 if category=='Leads' else .17 if category=='Plucks' else .08 if category=='Stabs' else .24 if category=='Pads' else .14
    s.update(reverbEnabled=1,reverb=wet,reverbSize=.68 if category=='Pads' else .48,reverbDamping=.45,reverbWetLowGain=-12,reverbWetHighGain=-2,delayEnabled=int(category in ('Leads','Plucks')),echoMode=2,echoSyncL=4,echoSyncR=5,echoMix=.10 if category=='Leads' else .16,delayFeedback=.20,delayWetLowGain=-12,eqEnabled=1,eqMode0=4,eq0Frequency=85,eq0Q=.7071)
    routes=[dict(source=0,target='cutoff',depth=.55),dict(source=1,target='reverb',depth=.12),dict(source=2,target='filterInputDrive',depth=.10)]
    if category=='Plucks':routes+=[dict(source=0,target='echoMix',depth=-.1),dict(source=0,target='reverb',depth=-.08),dict(source=0,target='ampSustain',depth=.45)]
    suffix={'Leads':'Lead','Plucks':'Pluck','Stabs':'Stab','Pads':'Atmosphere','Instruments':'Instrument','Arps':'Arp','Bass':'Bass'}[category]
    return dict(name=instrument['name'].removeprefix('Infinity ')+' '+suffix,category=category,tags=f'{category}, Reference Recordings, Factory 400',settings=s,routes=routes,macro_labels=['OPEN','SPACE','BITE'],sound_quality_revision=1,factory_map=instrument['id'],sample_name=instrument['name'],description='Onset-reviewed recording with keyboard zones, clean performance envelopes and balanced spatial effects.')

def saws():
    specs=[('Atlas Saw',0,0,3,1,.07,.03,.0,0,0),('Skyline Supersaw',0,0,7,3,.18,.08,.32,0,0),('Velvet Supersaw',6,0,5,3,.13,.09,.28,1,0),('Iron Saw Stack',0,1,5,2,.11,.04,.28,-1,3),('Solar Saw Choir',0,6,7,2,.21,.06,.24,1,0),('Prism Pulse Saw',0,1,3,3,.08,.10,.34,0,3)]
    rows=[]
    for name,w1,w2,u1,u2,d1,d2,mix,octave,warp in specs:
        s=dict(source=0,wave=w1,osc1Unison=u1,osc1Detune=d1,osc1Blend=.72,osc1Width=.80,osc1UnisonMode=1 if u1>=5 else 0,osc1Rand=1,osc1Gain=-2,osc2Enabled=int(mix>0),osc2Wave=w2+1,osc2Unison=u2,osc2Detune=d2,osc2Blend=.68,osc2Width=.85,osc2Octave=octave,osc2Gain=-7,mix=mix,osc2Warp=warp,osc2WarpAmount=.13 if warp else 0,ampTimed=1,ampLong=0,attack=.0015,ampDecay=.38,ampSustain=.78,release=.10,cutoff=10400 if 'Iron' in name else 13500,res=.12,filterEnvAmount=.4,filterDecay=.25,filterSustain=.3,filterInputDrive=.12,analogueCharacter=.07,labWarmth=.16,labMovement=.035,labVariation=.1,soundLife=.025,subEnabled=0,noiseLevel=0,chorusEnabled=1,chorusEngine=1,chorus=.10,chorusRate=.16,chorusDepth=.15,delayEnabled=1,echoMode=2,echoSyncL=4,echoSyncR=5,echoMix=.11,delayFeedback=.2,delayWetLowGain=-12,reverbEnabled=1,reverb=.12,reverbSize=.57,reverbWetLowGain=-12,eqEnabled=1,eqMode0=4,eq0Frequency=80,eq0Q=.7071,presetReferenceGain=0,presetTrim=0,gain=.65,outputSafety=1)
        rows.append(dict(name=name,category='Leads',tags='Leads, Saw, Supersaw, Factory 400',settings=s,routes=[dict(source=0,target='cutoff',depth=.45),dict(source=0,target='echoMix',depth=-.06),dict(source=0,target='reverb',depth=-.05),dict(source=1,target='osc1Width',depth=.20),dict(source=2,target='filterInputDrive',depth=.20)],macro_labels=['OPEN','WIDTH','BITE'],sound_quality_revision=1,description='Dedicated saw architecture with short articulation and a stable centre.'))
    return rows

def contrasting_keys():
    """Distinct instrument architectures for three measured sample duplicates."""
    result={}
    for id,name,settings in (
        (379,'Astral Celesta',dict(wave=20,osc2Wave=20,osc2Octave=1,osc2Gain=-18,mix=.22,ampDecay=2.4,ampSustain=0,release=.25,cutoff=12500,filterEnvAmount=.2,filterDecay=.7,reverb=.32,echoMix=.20)),
        (385,'Circuit Clavinet',dict(wave=49,osc1Warp=3,osc1WarpAmount=.09,osc2Wave=4,osc2Octave=-1,osc2Gain=-16,mix=.14,ampDecay=.48,ampSustain=.2,release=.1,cutoff=4000,filterEnvAmount=1.1,filterDecay=.11,filterSustain=0,res=.22,reverb=.25,echoMix=.14)),
        (398,'Neon Tines',dict(wave=2,osc1Warp=1,osc1WarpAmount=.09,osc2Wave=3,osc2Octave=2,osc2Gain=-24,mix=0,ampDecay=1.6,ampSustain=.12,release=.28,cutoff=14000,filterEnvAmount=0,ampVelocity=.5,reverb=.29,echoMix=.18))):
        row=copy.deepcopy(saws()[0]);row.update(name=name,category='Instruments',tags='Instruments, Keys, Factory 400',macro_labels=['TONE','WIDTH','SPACE'])
        row['settings'].update(osc1Unison=1,osc2Enabled=1,osc2Unison=1,osc1Rand=0,osc2Rand=0,osc1PhaseReset=1,osc2PhaseReset=1,osc1Detune=0,osc2Detune=0,attack=.0015,filterInputDrive=0,chorusEnabled=0,analogueCharacter=.02,labWarmth=.05,labMovement=0,labVariation=.02,soundLife=0)
        row['settings'].update(settings)
        row['routes']=[dict(source=0,target='osc1WarpAmount' if id==398 else 'cutoff',depth=.12 if id==398 else .25),dict(source=1,target='osc1Width',depth=.20),dict(source=2,target='reverb',depth=.15),dict(source=2,target='echoMix',depth=.10)]
        row['description']={379:'Clear bell and glass octaves with a decaying celesta articulation.',385:'Clavinet reed and low triangle body with a short resonant filter snap.',398:'Sine carrier and an upper sine FM modulator for electric tine harmonics; TONE adds metallic brightness.'}[id]
        result[id]=row
    return result

def main():
    p=argparse.ArgumentParser();p.add_argument('work',type=Path);a=p.parse_args();work=a.work
    before=work/'FACTORY_BEFORE.json'
    if not before.exists():before.write_bytes((FOLDER/'Recipes.json').read_bytes())
    rows=json.loads(before.read_text());candidates=json.loads((work/'SERUM_RECIPES.json').read_text());audit=json.loads((work/'serum-survey/collection-survey_1.json').read_text());assert len(audit)==80
    duplicate_pairs=measured_duplicates(candidates,audit);omit={x['omit'] for x in duplicate_pairs};candidates=[x for i,x in enumerate(candidates,1) if i not in omit]
    instruments=json.loads((ROOT/'docs/preset-refresh/INSTRUMENTS.json').read_text());analysis=json.loads((work/'UPLOAD_ANALYSIS.json').read_text());selected=farthest(instruments,analysis,50);bykind=collections.defaultdict(list)
    for row in instruments:bykind[row['kind']].append(row)
    changes=[];chosen_maps=set()
    def replace(index,new,why):
        prior=rows[index];new=copy.deepcopy(new);new['refresh_revision']=1;rows[index]=new
        changes.append(dict(id=f'A{index+1:03d}',before=prior['name'],after=new['name'],reason=why))
        if new.get('factory_map'):chosen_maps.add(new['factory_map'])
    # Rebuild the crowded lead category from actual owner patches plus clearly
    # differentiated saw voices and farthest-separated recorded lead colours.
    indices=[i for i,r in enumerate(rows) if r['category']=='Leads'];lead=[x for x in candidates if x['category']=='Leads']+saws()
    sustained=[x for x in selected if min(z['frames']/z['sample_rate'] for z in x['zones'])>.7]
    lead+=[sampled(x,'Leads') for x in sustained[:len(indices)-len(lead)]]
    assert len(lead)==95
    for i,row in zip(indices,lead):replace(i,row,'Distinct owner design / saw architecture / measured recorded colour')
    for category in ('Pads','Plucks'):
        candidate=[x for x in candidates if x['category']==category];indices=[i for i,r in enumerate(rows) if r['category']==category]
        for i,row in zip(indices[-len(candidate):],candidate):replace(i,row,'Owner-designed envelope and oscillator structure')
    # Four real multisampled synth pianos replace the repeated faux-string
    # keyboard patches; new sampled plucks/stabs add different transients.
    piano_slots=[373,376,381,399]
    for i,instrument in zip(piano_slots,sorted(bykind['piano'],key=lambda x:x['number'])):replace(i,sampled(instrument,'Instruments'),'New piano keyboard zones')
    used_lead={r['factory_map'] for r in lead if r.get('factory_map')}
    unused=[x for x in selected if x['id'] not in used_lead]
    for category,count,start in [('Plucks',12,0),('Stabs',10,12)]:
        indices=[i for i,r in enumerate(rows) if r['category']==category and not r.get('refresh_revision') and r['settings'].get('source',0)<27]
        for i,instrument in zip(indices[-count:],unused[start:start+count]):replace(i,sampled(instrument,category,instrument['number']),'Distinct sampled articulation')
    # Replace every old factory choir source in the active bank. Historical
    # samples remain available for saved projects, never silently overwritten.
    choirs=sorted(bykind['choir'],key=lambda x:x['number']);choir_index=collections.Counter();used_choir_stabs=set()
    for i,row in enumerate(rows):
        if 27<=row['settings'].get('source',0)<=44:
            category=row['category'];variant=choir_index[category];instrument=choirs[variant%len(choirs)];new=sampled(instrument,category,variant);new['name']=row['name']
            if category=='Arps':
                new['tags']=row['tags']
                new['settings'].update({k:v for k,v in row['settings'].items() if k.startswith(('step','tranceArp','pattern','arp')) or k=='sequenceLength'})
            if category=='Stabs':used_choir_stabs.add(instrument['id'])
            if variant>=len(choirs):
                new['settings'].update(sampleOscEnabled=1,osc2Enabled=1,osc2Wave=[3,4,7,18][variant%4],osc2Gain=-20,osc2Octave=1,osc2Unison=1,osc2Width=.25,cutoff=6400+(variant%4)*850)
                new['description']='Straight choir with a quiet stable harmonic synth layer; no amplitude or pitch LFO.'
            replace(i,new,'Replace previous choir recording; no amplitude/pitch LFO');choir_index[category]+=1
    # Add ten clear choir stabs rather than a set of over-modulated variants.
    indices=[i for i,r in enumerate(rows) if r['category']=='Stabs' and not r.get('refresh_revision')]
    missing=[x for x in choirs if x['id'] not in used_choir_stabs]
    for i,instrument in zip(indices[-len(missing):],missing):replace(i,sampled(instrument,'Stabs'),'New straight choir stab recording')
    # The first full native survey found two remaining pad pairs with nearly
    # identical spectra and envelopes. Replace the repeated string architecture
    # and use a separate reed/bell architecture for the correlated choir pair.
    glass=copy.deepcopy(saws()[0]);glass.update(name='Ocean Prism',category='Pads',tags='Pads, Glass, Air, Factory 400',macro_labels=['OPEN','WIDTH','SPACE'])
    glass['settings'].update(wave=19,osc1Unison=2,osc1Detune=.055,osc2Wave=4,osc2Unison=1,osc2Octave=-1,osc2Gain=-10,mix=.25,attack=.48,ampDecay=1.5,ampSustain=.65,release=.62,cutoff=9000,filterEnvAmount=.35,filterDecay=1.8,filterSustain=.65,noiseLevel=.0035,labMovement=.025,chorus=.16,reverb=.44,echoMix=.20)
    glass['routes']=[dict(source=0,target='cutoff',depth=.25),dict(source=1,target='osc1Width',depth=.25),dict(source=2,target='reverb',depth=.12),dict(source=2,target='echoMix',depth=.08)]
    glass['description']='Airy glass and triangle architecture with a quiet lower body, slow articulation and spacious repeats.'
    replace(332,glass,'Near-duplicate string pad replaced after the complete native similarity survey')
    hybrid=copy.deepcopy(saws()[0]);hybrid.update(name='Solar Reed Aurora',category='Pads',tags='Pads, Reed, Bell, Air, Factory 400',macro_labels=['OPEN','WIDTH','SPACE'])
    hybrid['settings'].update(source=0,wave=14,osc1Unison=3,osc1Detune=.08,osc1Width=.66,osc2Wave=21,osc2Octave=1,osc2Unison=1,osc2Detune=0,osc2Gain=-14.8,mix=.32,cutoff=5400,res=.2,filterEnvAmount=.7,filterAttack=.8,filterDecay=1.4,filterSustain=.5,attack=.22,ampDecay=1.4,ampSustain=.72,release=.65,labMovement=.02,reverb=.44,echoMix=.18,chorusEnabled=1,chorusEngine=1,dimensionMode=2,dimensionWidth=.72,dimensionTone=.68,chorus=.14)
    hybrid['routes']=[dict(source=0,target='cutoff',depth=.35),dict(source=1,target='osc1Width',depth=.25),dict(source=2,target='reverb',depth=.12),dict(source=2,target='echoMix',depth=.08)]
    hybrid['description']='Hollow reed haze with an upper bell layer, a slow filter bloom and spacious stereo repeats.'
    replace(337,hybrid,'Correlated choir pad replaced with a contrasting reed/bell architecture after the second native survey')
    for id,row in contrasting_keys().items():replace(id-1,row,'Repeated sampled keys replaced with a separate instrument architecture after native comparison')
    pad_changes=[];string_changes=[]
    for i,row in enumerate(rows):
        s=row['settings']
        if row['category']=='Leads' and s.get('source',0)==0:
            # The source synth has different SIMD/unison costs. Preserve the
            # detune geometry and centre blend with a practical voice count.
            s['osc1Unison']=min(7,s.get('osc1Unison',1));s['osc2Unison']=min(4,s.get('osc2Unison',1))
        if row['category']=='Pads':
            old=[s.get('attack'),s.get('release'),s.get('ampLong')];s['ampLong']=0
            # A phrase follows the new chord promptly; the global reverb keeps
            # the spacious tail without running old oscillator stacks for 3 s.
            s['release']=min(.75,s.get('release',.65)) if row.get('refresh_revision') else [.52,.60,.68,.58,.72][i%5]
            if not row.get('refresh_revision'):s['attack']=[.55,.72,.84,.38,.66][i%5];s['ampDecay']=min(1.8,s.get('ampDecay',1.8))
            if s.get('source',0)==0:
                s['osc1Unison']=min(4,s.get('osc1Unison',1));s['osc2Unison']=min(2,s.get('osc2Unison',1))
            pad_changes.append(dict(id=i+1,before=old,after=[s.get('attack'),s['release'],0]))
        source=s.get('source',0)
        if source in (23,24,25):
            before_start=s.get('sampleStart',0);minimum={23:.12,24:.09,25:.015}[source];s['sampleStart']=max(minimum,before_start)
            if before_start!=s['sampleStart']:string_changes.append(dict(id=i+1,source=source,before=before_start,after=s['sampleStart']))
        # Give the playable bank deliberate musical space, not near-dry wet
        # values. Match the timing/colour to the articulation and keep the low
        # side of the returns out of the dry bass fundamental.
        category=row['category'];variant=i%4
        if category in ('Leads','Plucks','Pads','Stabs','Instruments','Arps'):
            reverb_floor={'Leads':.28,'Plucks':.30,'Pads':.42,'Stabs':.22,'Instruments':.24,'Arps':.26}[category]
            delay_floor={'Leads':.24,'Plucks':.28,'Pads':.18,'Stabs':.12,'Instruments':.14,'Arps':.27}[category]
            s['reverbEnabled']=1;s['reverb']=max(s.get('reverb',0),reverb_floor+[0,.025,-.015,.01][variant])
            s['reverbSize']=max(s.get('reverbSize',0),.82 if category=='Pads' else .60);s['reverbWetLowGain']=-12;s['reverbWetHighGain']=-2.5
            s['delayEnabled']=1;s['echoMode']=2 if variant in (0,2) else 1;s['echoLink']=0
            s['echoSyncL']=[4,5,4,3][variant];s['echoSyncR']=[4,4,5,4][variant];s['echoOffsetL']=1;s['echoOffsetR']=1.5 if variant in (0,3) else 1
            s['echoMix']=max(s.get('echoMix',0),delay_floor);s['delayFeedback']=max(s.get('delayFeedback',0),.34 if category in ('Plucks','Arps') else .30);s['delayWetLowGain']=-14;s['delayWetHighGain']=-3
            # Keep a defined dry attack, with a richer shared tail. Add gentle
            # ensemble width only where the source is a sustained saw texture.
            if category in ('Pads','Leads') and s.get('source',0)==0 and s.get('osc1Unison',1)>=3 and variant in (0,2) and not s.get('chorusEnabled',0):
                s.update(chorusEnabled=1,chorusEngine=1,dimensionMode=2 if category=='Pads' else 1,dimensionWidth=.72,dimensionTone=.68,chorus=.16 if category=='Pads' else .11)
        if row.get('factory_map','').startswith('Refresh_Choir'):
            s['labMovement']=0;s['labVariation']=.02
    assert len(rows)==400 and len({r['name'] for r in rows})==400
    (FOLDER/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n')
    report=dict(changes=changes,pads=pad_changes,string_starts=string_changes,translated_near_duplicates=duplicate_pairs,owner_designs_kept=len(candidates),fresh_saw_leads=6,new_choir_stabs=10,previous_choir_sources_remaining=sum(27<=r['settings'].get('source',0)<=44 for r in rows),selected_recorded_instruments=sorted(chosen_maps))
    (ROOT/'docs/preset-refresh/FACTORY_CHANGES.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'{len(changes)} replacements; {len(pad_changes)} pad releases; {len(string_changes)} string starts; {len(duplicate_pairs)} redundant native translations omitted')

if __name__=='__main__':main()
