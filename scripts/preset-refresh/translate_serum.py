"""Author native interpretations of the owner's Serum 2 presets.

Uses actual embedded wave data when present. External factory tables, extra
oscillators, proprietary warp/FX models and some routes cannot be copied exactly;
every such limitation is recorded per preset. This does not claim compatibility.
"""
from pathlib import Path
import argparse, hashlib, json, math, re
import numpy as np
from scipy import signal
from inspect_uploads import serum
import gzip

ROOT=Path(__file__).resolve().parents[2]
INVENTORY={p['id']:p for p in json.loads(gzip.decompress((ROOT/'docs/precision-performance/Parameter-Inventory.json.gz').read_bytes()))['parameters']}
NAMES=['Prism Detuned','Signal Four','Saw Meridian','Silken Circuit','Pulse Strike','Copper Throat','Topline Voltage','Star Chime','Wax Current','Hex Motion','Alarm Reactor','Driftline','Liquid Signal','Acid Current','Celestial Voltage','Water Reactor','Atmospheric Forge','Rebel Stack','Boxcar Saw','Heritage Stack','Longwave Signal','Charcoal Edge','Cosmic Voltage','Deliverance Arc','Aether Bloom','Azure Fuzz','Hardlight Opening','Hybrid Orbit','Fuzzy Lantern','Jigsaw Current','Giant Keys','Lush Horizon','Velvet Stacks','Colossal Saw','Melodic Current','Rake Circuit','Polyhedral','Willpower','Orbital Expansion','Hex Return','Dreamway','Everyday Haze','Sky Current II','Launchlight','Heritage Pluck','Silent Cathedral','German Glass','Resurgent Pluck','Retro Current','Skyline Pluck','Welcome Voltage','Iron Fist','Millennial Signal','Angel Circuit','Solo Afterglow','Tocatta Prism','Binary Arc','Blank Canvas II','Azure Tension','Living Boards','Cocoon Voltage','Strong Arrival','Longwave Answer','Rally Horn','District Voltage','Mainstage Flash','Coastal Glass','Grandmaster Arc','Aegean Prism','Headstrong','Love Frequency','Party Current','Love Voltage','Metro Signal','Pulsewidth Authority','Polar Light','Hong Kong Signal','Desert Static','Electric Bliss','Storm Circuit']
def params(node):return node.get('plainParams') if isinstance(node.get('plainParams'),dict) else {}
def bound(x,low,high):return min(high,max(low,float(x)))
def db(x):return max(-60,20*math.log10(max(1e-4,float(x))))

def frames(wt,issues,label):
    data=wt.get('embeddedWTData')
    if isinstance(data,list) and len(data)>=2048 and len(data)%2048==0:
        f=np.asarray(data,dtype=float).reshape(-1,2048)
        if not np.isfinite(f).all():raise ValueError('Non-finite wavetable')
        ix=np.linspace(0,len(f)-1,32);low=np.floor(ix).astype(int);high=np.minimum(len(f)-1,low+1);t=ix-low
        return signal.resample(f[low]*(1-t[:,None])+f[high]*t[:,None],512,axis=1)
    path=str(wt.get('relativePathToWT',wt.get('tableDisplayName','Default Shapes'))).lower()
    issues.append(f'{label}: external table "{path}" not embedded; native waveform interpretation')
    phase=np.arange(512)/512;sin=np.sin(2*np.pi*phase);saw=2*phase-1;tri=1-4*abs(phase-.5);square=np.where(phase<.5,1.,-1.)
    if 'default shapes' in path:return np.array([saw for _ in range(32)])
    if 'basic shapes' in path:
        shapes=np.array([sin,tri,saw,-saw,square,np.where(phase<.25,1.,-1.),np.where(phase<.125,1.,-1.),sin])
        ix=np.linspace(0,7,32);lo=ix.astype(int);hi=np.minimum(7,lo+1);t=ix-lo;return shapes[lo]*(1-t[:,None])+shapes[hi]*t[:,None]
    base=tri if 'tri' in path else sin if any(s in path for s in ('sin','flute')) else square if any(s in path for s in ('sqr','square','pwm','pw')) else saw
    return np.array([base for _ in range(32)])

def warp_table(table,mode,amount,issues,label):
    if not mode:return table,0
    if mode=='kPWM':return table,3
    if mode=='kPD_OSC':return table,1
    if amount<=0:return table,0
    issues.append(f'{label}: {mode} interpreted as a static table transform; its modulation is not identical')
    p=np.arange(512)/512
    if mode=='kSync':phase=p*(1+7*amount)
    elif mode in ('kBendPos','kBendNeg','kBendPosNeg'):
        power=2**((1 if mode!='kBendNeg' else -1)*amount*2);phase=p**power
    elif mode=='kASYMPos':phase=p+amount*.18*np.sin(2*np.pi*p)
    elif mode=='kFlip':phase=np.where(p<.5,p,p-.5*amount)
    else:
        if mode=='kDistHardClip':return np.clip(table*(1+7*amount),-1,1),0
        issues.append(f'{label}: {mode} has no direct native equivalent; omitted')
        return table,0
    return np.array([np.interp(phase%1,np.r_[p,1],np.r_[row,row[0]]) for row in table]),0

def env(node,defaults):
    p=params(node);return [float(p.get('kParam'+key,default)) for key,default in zip(['Attack','Hold','Decay','Sustain','Release'],defaults)]

def translate(meta,data,index,table_dir):
    category='Pads' if meta['presetName'].startswith('PAD') else 'Plucks' if meta['presetName'].startswith('PLUCK') else 'Leads'
    issues=[];s=dict(source=0,mix=.42,ampTimed=1,ampLong=0,cleanVCO=1,manualUnison=1,modernUnison=1,independentWTPos=1,osc1PhaseReset=0,osc2PhaseReset=0,analogueCharacter=.045,labMovement=.025,labVariation=.06,soundLife=.025,gain=.65,presetReferenceGain=0,presetTrim=0,outputSafety=1,levelMatch=1)
    tables=[];positions=[]
    for n in range(2):
        label=f'osc{n+1}';node=data['Oscillator'+str(n)];p=params(node);wt=node['WTOsc'+str(n)];q=params(wt)
        s[label+'Enabled']=int(p.get('kParamEnable',n==0)>.5);s[label+'Unison']=int(bound(p.get('kParamUnison',1),1,8 if category=='Pads' else 12))
        if p.get('kParamUnison',1)>s[label+'Unison']:issues.append(label+': unison count limited for practical CPU use')
        s[label+'Detune']=bound(p.get('kParamDetune',.1),0,1);s[label+'Blend']=bound(p.get('kParamDetuneWid',75)/100,0,1)
        s[label+'UnisonMode']={'kDetuneSuper':1,'kDetuneExp':2,'kDetuneInv':3,'kDetuneRandom':4}.get(p.get('kParamDetuneMode'),0)
        s[label+'Width']=bound(p.get('kParamUnisonStereo',75)/100,0,1)
        s[label+'Octave']=int(bound(p.get('kParamOctave',0),-3,3));s[label+'Semitone']=int(bound(p.get('kParamPitch',0),-12,12));s[label+'Tune']=bound(p.get('kParamFine',0),-50,50)
        s[label+'Gain']=db(p.get('kParamVolume',.75));s[label+'Pan']=bound(p.get('kParamPan',0)/50,-1,1)
        s[label+'Phase']=bound(q.get('kParamInitialPhase',180)/360,0,1);s[label+'Rand']=bound(q.get('kParamRandomPhase',100)/100,0,1)
        amount=bound(q.get('kParamWarp',0),0,1);table,mode=warp_table(frames(wt,issues,label),q.get('kParamWarpMenu'),amount,issues,label)
        s[label+'Warp']=mode;s[label+'WarpAmount']=amount if mode else 0
        if q.get('kParamWarpMenu2'):issues.append(label+': second serial warp stage not available')
        tables.append(table);positions.append(bound(q.get('kParamTablePos',0)/256,0,1))
    # One shared custom table supports two independent oscillator positions:
    # place the 32 source-A frames and 32 source-B frames in separate halves.
    table=np.clip(np.concatenate(tables),-1,1).astype('<f4');blob=table.tobytes();digest=hashlib.sha256(blob).hexdigest();path=table_dir/(digest[:20]+'.f32');path.write_bytes(blob)
    s.update(wave=30,osc2Wave=31,wavetableScan=positions[0]*31/63,osc2WTPos=(32+positions[1]*31)/63)
    s['mix']=.5 if s['osc2Enabled'] else 0
    a,h,d,su,r=env(data['Env0'],(.001,0,1,1,.015));scale=1
    if category=='Pads':a=min(a,.95);r=min(r,.95)
    elif max(a,r)>1:scale=3;s['ampLong']=1
    s.update(attack=bound(a/scale,.001,1),ampHold=bound(h/scale,0,1),ampDecay=bound(d/scale,.005,8),ampSustain=bound(su,0,1),release=bound(r/scale,.006,1))
    a,h,d,su,r=env(data['Env1'],(.001,0,.35,0,.1));s.update(filterAttack=bound(a,0,1),filterHold=bound(h,0,1),filterDecay=bound(d,.005,8),filterSustain=bound(su,0,1),filterRelease=bound(r,0,1))
    filt=params(data['VoiceFilter0']);ft=filt.get('kParamType','MgL12');enabled=filt.get('kParamEnable',0)>.5 and filt.get('kParamWet',100)>.01
    s.update(routeA=int(enabled),routeB=int(enabled),filterMode=6 if '303' in ft else 5 if ft=='LadderMg' else 2 if ft.startswith('HP') else 3 if ft in ('B24','PP12') else 4 if any(x in ft for x in ('24','18')) else 0,cutoff=bound(20*1000**float(filt.get('kParamFreq',1)),20,20000),res=bound(filt.get('kParamReso',0)/100,0,.9),filterInputDrive=bound(filt.get('kParamDrive',0)/100,0,.55),filterEnvAmount=0)
    if ft not in ('MgL12','MgL24','L12','L24','HP12','LadderMg'):issues.append('Source filter '+ft+': closest native filter interpretation')
    glob=params(data['Global0']);s.update(voiceMode=2 if glob.get('kParamLegato',0)>.5 else 1 if glob.get('kParamMonoToggle',0)>.5 else 0,glideTime=bound(glob.get('kParamPortamentoTime',0),0,.12))
    routes=[]
    for key,node in data.items():
        if not key.startswith('ModSlot') or not isinstance(node.get('plainParams'),dict):continue
        source=node.get('source',[0,0])[0];target=node.get('destModuleParamName');module=node.get('destModuleTypeString');amount=float(params(node).get('kParamAmount',0))/100
        if module=='VoiceFilter' and target=='kParamFreq' and source in (2,3,4,5):s['filterEnvAmount']=bound(s['filterEnvAmount']+amount*4,-4,4)
        elif module=='VoiceFilter' and target=='kParamFreq' and source in (25,26,27):routes.append(dict(source=source-25,target='cutoff',depth=bound(amount,-1,1)))
        elif module=='Oscillator' and target=='kParamVolume' and node.get('destModuleID') in (0,1) and amount>0:
            label='osc'+str(node['destModuleID']+1);level=10**(s[label+'Gain']/20);s[label+'Gain']=db(min(1,level+amount))
            issues.append(label+': amplitude modulation interpreted at its playable peak through the main amp envelope')
        elif module=='WTOsc' and target in ('kParamWarp','kParamWarp2') and node.get('destModuleID') in (0,1):
            oscillator=int(node['destModuleID']);label='osc'+str(oscillator+1)
            menu=params(data['Oscillator'+str(oscillator)]['WTOsc'+str(oscillator)]).get('kParamWarpMenu','')
            native_mode={'kPWM':3,'kPD_OSC':1,'kBendPos':2,'kBendNeg':2,'kBendPosNeg':2}.get(menu)
            if native_mode is not None:
                s[label+'Warp']=native_mode
                if source in (2,3,4,5):s[label+'WarpEnvelope']=2;s[label+'WarpAmount']=min(.32,max(s[label+'WarpAmount'],abs(amount)*.4))
                elif source in (25,26,27):routes.append(dict(source=source-25,target=label+'WarpAmount',depth=bound(amount*.5,-.4,.4)))
                else:routes.append(dict(source=2,target=label+'WarpAmount',depth=min(.25,abs(amount)*.35)))
                issues.append(label+': source warp motion interpreted through native envelope or BITE performance control')
            else:issues.append(label+': unsupported dynamic source warp; static table interpretation retained')
        else:issues.append(f'Modulation source {source} to {module}.{target}: not translated automatically')
    # Owner patches often initialise a closed cutoff and rely on controller
    # automation. Factory interpretations must speak before any automation.
    if enabled and s['filterMode']!=2:
        floor=1100 if category=='Pads' else 350 if category=='Plucks' else 550 if s['filterEnvAmount']>=1.5 else 1400
        if s['cutoff']<floor:s['cutoff']=floor;issues.append('Initial cutoff raised for a playable factory starting point; OPEN still extends the range')
    # Translate measured FX settings, leaving room for note articulation. The
    # native algorithms are different and the report makes that explicit.
    for rack in range(3):
        for fx in data['FXRack'+str(rack)].get('FX',[]):
            for kind,node in fx.items():
                if not isinstance(node,dict) or not kind.startswith('FX'):continue
                p=params(node);wet=bound(p.get('kParamWet',20)/100,0,1)
                if kind=='FXReverb':s.update(reverbEnabled=1,reverb=min(.32,wet),reverbSize=bound(p.get('kParamSize',55)/100,.15,.9),reverbDamping=.48,reverbWetLowGain=-10,reverbWetHighGain=-2)
                elif kind=='FXDelay':s.update(delayEnabled=1,echoMix=min(.27,wet),echoMode=2,echoSyncL=4,echoSyncR=5,delayFeedback=bound(p.get('kParamFeedback',25)/100,.05,.5),delayWetLowGain=-12)
                elif kind=='FXChorus':s.update(chorusEnabled=1,chorusEngine=1,chorus=min(.28,wet),chorusRate=.18,chorusDepth=.22,chorusDelay=8)
                elif kind in ('FXDist','FXDistortion'):
                    if wet>0 and p.get('kParamEnable',1)>.5:
                        modes={'kTube':0,'kSoftClip':1,'kHardClip':2,'kDiode1':3,'kDiode2':4,'kLinFold':5,'kSinFold':6,'kZeroSquare':7,'kDownsample':8,'kAsym':9,'kRectify':10,'kTapeSat':17}
                        s.update(distEnabled=1,distType=modes.get(p.get('kParamMode'),0),distHot=0,distDrive=bound(p.get('kParamDrive',35)/100,0,.85),distMix=min(.85,wet),distInput=0,distTone=11500)
                        issues.append('Source distortion translated to the corresponding native character; transfer curves are not identical')
                elif kind=='FXComp':s.update(compEnabled=1,compAmount=.22)
                else:issues.append(kind+': native performance FX approximation / omitted')
    if s.get('osc1Warp',0)==1 and not s['osc2Enabled']:issues.append('FM source oscillator is silent in mix but remains available as a modulator')
    # Musical performance macros, with a useful open-lead change rather than a
    # large wet wash as the cutoff is raised.
    if not any(r['source']==0 and r['target']=='cutoff' for r in routes):routes.append(dict(source=0,target='cutoff',depth=.55))
    if s.get('delayEnabled'):routes.append(dict(source=0,target='echoMix',depth=-.12))
    if s.get('reverbEnabled'):routes.append(dict(source=0,target='reverb',depth=-.10))
    routes.extend([dict(source=1,target='osc1Width',depth=.22),dict(source=2,target='filterInputDrive',depth=.16)])
    s['eqEnabled']=1;s.update(eqMode0=4,eq0Frequency=65 if category=='Pads' else 95,eq0Q=.7071)
    for key,value in list(s.items()):
        if key not in INVENTORY:raise ValueError('Unknown native parameter '+key)
        spec=INVENTORY[key];clamped=bound(value,spec['minimum'],spec['maximum'])
        if abs(clamped-value)>1e-5:issues.append(f'{key}: source value limited to the native control range')
        s[key]=int(round(clamped)) if spec['type'] in ('boolean','choice','integer') else clamped
    name=NAMES[index]
    return dict(name=name,category=category,tags=f'{category}, Owner Designs, Reference Refresh',settings=s,routes=routes,macro_labels=['OPEN','WIDTH','BITE'],wavetable_file=str(path.relative_to(ROOT)),sound_quality_revision=1,description='Trance voice with OPEN for filter brightness, WIDTH for stereo spread and BITE for harmonic character.'),dict(source=meta['presetName'],author=meta.get('presetAuthor',''),native_name=name,limitations=list(dict.fromkeys(issues)),embedded_tables=sum('embeddedWTData' in data['Oscillator'+str(n)]['WTOsc'+str(n)] for n in range(2)))

def main():
    p=argparse.ArgumentParser();p.add_argument('manifest',type=Path);p.add_argument('out',type=Path);a=p.parse_args();table_dir=ROOT/'native-vst3/Presets/Factory400/Tables';table_dir.mkdir(exist_ok=True);rows=[];report=[];names=set()
    for index,entry in enumerate(json.loads(a.manifest.read_text())):
        meta,data=serum(entry['result']['path']);row,info=translate(meta,data,index,table_dir)
        # Separately uploaded variants can have the same display name.
        if row['name'] in names:row['name']+=' II';info['native_name']=row['name']
        names.add(row['name']);rows.append(row);report.append(info)
    a.out.write_text(json.dumps(rows,indent=2)+'\n');a.out.with_name('SERUM_TRANSLATION_PRIVATE.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'Authored {len(rows)} native interpretations; {sum(x["embedded_tables"] for x in report)} embedded oscillator tables retained')

if __name__=='__main__':main()
