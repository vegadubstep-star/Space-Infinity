"""Give every factory sound active, role-aware performance assignments.

Zero remains the starting point. New space/ensemble returns start at zero
where the original patch was dry; performance movement brings them in.
"""
import argparse, copy, json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]

def author(row):
    s=row['settings'];routes=row['routes'];category=row['category'];sample=s.get('source',0)!=0
    routes[:]=[r for r in routes if r['source'] not in (6,7,8)]
    def add(source,target,depth):
        if not any(r['source']==source and r['target']==target for r in routes):routes.append(dict(source=source,target=target,depth=depth))
    # Energy adds articulation and harmonic character rather than just gain.
    add(6,'filterInputDrive',.20 if category=='Bass' else .16)
    add(6,'drive',.22 if category=='Bass' else .16)
    add(6,'cutoff',.10)
    if row['macro_labels'][0]=='LEVEL':
        add(6,'osc1Gain',.02272727) # +1.5 dB, with the low fundamental retained.
        # WIDTH adds a quiet upper layer when the patch has only a mono sub.
        if not s.get('osc2Enabled',0):
            s.update(osc2Enabled=1,osc2Wave=4,osc2Octave=2,osc2Unison=3,osc2Gain=-18,osc2Width=.95,osc2Detune=.08,mix=0)
        # Existing authored subs may already have their upper oscillator
        # enabled at mix=0. Width must bring it in on subsequent refreshes too.
        if s.get('mix',0)<.85:add(7,'mix',.12)
        add(7,'osc2Width',.55)
    else:
        add(7,'osc1Width',.28);add(7,'osc2Width',.28)
        if not s.get('chorusEnabled',0):s.update(chorusEnabled=1,chorus=0,chorusEngine=1,dimensionMode=1,dimensionWidth=.9,dimensionTone=.7)
        add(7,'chorus',.16)
    # Mono recordings need an audible stereo path, not a width destination on
    # an oscillator that isn't being heard.
    if sample:
        if not s.get('chorusEnabled',0):s.update(chorusEnabled=1,chorus=0,chorusEngine=1,dimensionMode=1,dimensionWidth=.9,dimensionTone=.7)
        add(7,'chorus',.18)
    if not s.get('reverbEnabled',0):s.update(reverbEnabled=1,reverb=0,reverbSize=.58,reverbWetLowGain=-18,reverbWetHighGain=-3)
    if not s.get('delayEnabled',0):s.update(delayEnabled=1,echoMix=0,echoMode=2,echoLink=0,echoSyncL=4,echoSyncR=5,echoOffsetL=1,echoOffsetR=1,delayFeedback=.28,delayWetLowGain=-18,delayWetHighGain=-3)
    add(8,'reverb',.10 if category=='Bass' else .16)
    add(8,'echoMix',.08 if category=='Bass' else .12)
    if category in ('Bass','Stabs'):add(8,'release',.08)
    # A fully spread unison and fully wet Dimension return have no remaining
    # headroom in the ordinary width/mix targets. Use the ensemble's actual
    # spread control, preserving the original sound at zero macro position.
    saturated_width=s.get('osc1Width',.45)>=.999 and (not s.get('osc2Enabled',0) or s.get('osc2Width',.55)>=.999)
    if saturated_width and s.get('chorus',0)>=.999 and s.get('chorusEngine',0)==1 and s.get('dimensionWidth',1)<1.45:
        depth=min(.2,(1.5-s.get('dimensionWidth',1))/1.5)
        add(7,'dimensionWidth',depth)
        for source,label in enumerate(row['macro_labels']):
            if label=='WIDTH':add(source,'dimensionWidth',depth)
    # Repair named custom controls where the oscillator-only assignment would
    # be ineffective on a sampled sound. Keep the owner's other destinations.
    for source,label in enumerate(row['macro_labels']):
        if label=='WIDTH':
            active_a=s.get('osc1Enabled',1) and s.get('osc1Unison',1)>1 and s.get('osc1Blend',.75)>.001 and (s.get('osc1Detune',.12)>1e-5 or s.get('osc1Rand',1)>.001 and not s.get('osc1PhaseReset',0)) and s.get('osc1Width',.45)<.999
            active_b=s.get('osc2Enabled',0) and s.get('osc2Unison',1)>1 and s.get('osc2Blend',.75)>.001 and (s.get('osc2Detune',.08)>1e-5 or s.get('osc2Rand',1)>.001 and not s.get('osc2PhaseReset',0)) and s.get('osc2Width',.55)<.999
            if active_a:add(source,'osc1Width',.22)
            if not active_a and active_b:add(source,'osc2Width',.22)
            if sample or not (active_a or active_b):add(source,'chorus',.16)
        if label in ('OPEN','TONE'):add(source,'filterInputDrive',.10)
        if label=='OPEN' and category in ('Leads','Plucks') and s.get('ampSustain',.8)<.55:
            add(source,'ampSustain',.65-s.get('ampSustain',.8))
        if label=='BODY' and sample:add(source,'filterInputDrive',.14)
        if label in ('OPEN','TONE','BITE','BODY') and not s.get('routeA',1):
            # A bypassed filter cannot add bite or open the audible oscillator.
            # Preserve the starting sound and colour it after the bypass path.
            add(source,'drive',.18 if label in ('BITE','BODY') else .12)
            if label=='OPEN':row['macro_labels'][source]='TONE'
    for source in range(9):assert sum(r['source']==source for r in routes)<=16
    row['performance_revision']=1
    return row

def main():
    p=argparse.ArgumentParser();p.add_argument('work',type=Path);a=p.parse_args();folder=ROOT/'native-vst3/Presets/Factory400';before=a.work/'BEFORE_PERFORMANCE.json'
    if not before.exists():before.write_bytes((folder/'Recipes.json').read_bytes())
    rows=[author(copy.deepcopy(r)) for r in json.loads(before.read_text())]
    (folder/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n')
    print('Authored Energy, Width and Space for all',len(rows),'sounds, including sampled/mono sources and named custom controls')

if __name__=='__main__':main()
