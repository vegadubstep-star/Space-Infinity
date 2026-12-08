"""Build playable single-note captures from supplied audio demonstrations.

No whole melodic phrase is hidden inside a bass/lead note. Stable pitched
regions, source trimming and loop choices are recorded for review. These are
audio-derived instruments, not claims of decoding a missing preset archive.
"""
from pathlib import Path
import argparse, hashlib, json, math, struct, sys, xml.etree.ElementTree as ET
import numpy as np
from scipy import signal
from inspect_uploads import audio
from prepare_instruments import pcm24
from performance_routes import author
from reconstruct_uploads import ROOT
import build as bank

TITLES=['Sunward Bloom','Verdant Strings','Parade Lights','Regal Horizon','Cloud Atlas','Amber Memory','Coastal Mutes','Shore Glass','Breath of Dawn','Photon Flash','Zenith Rays','Distant Terrain','Parallel Worlds','Alien Circuit','Chrome Blade','Dark Matter','Driven Current','Tidal Gate','First Particle','Destiny Thread','Elastic Orbit','Signal Pursuit','Dream Navigator','Fifth Horizon','Night Foundation','Saw Hammer','Weekly Motion','Return Current','Solar Foundation','Rolling Stone','Low Orbit','Ayla Lantern','July Flame','Jupiter Horizon']

def frame_pitch(x,sr,root_class=None):
    n=32768;window=x*np.hanning(len(x));mag=np.abs(np.fft.rfft(window,n));freq=np.fft.rfftfreq(n,1/sr)
    keys=np.arange(24,97);fund=[];score=[]
    for key in keys:
        hz=440*2**((key-69)/12);harmonics=[]
        for h in range(1,9):
            at=hz*h;lo=np.searchsorted(freq,at*.985);hi=np.searchsorted(freq,at*1.015)+1
            harmonics.append(float(np.max(mag[lo:hi])) if hi>lo and lo<len(mag) else 0)
        fund.append(harmonics[0]);score.append(2*harmonics[0]+sum(value/(i+1) for i,value in enumerate(harmonics)))
    fund=np.asarray(fund);score=np.asarray(score)
    allowed=np.ones(len(keys),dtype=bool) if root_class is None else keys%12==root_class
    score[fund<max(fund[allowed])*.16]=0;unrestricted=score.copy();score[~allowed]=0
    pick=int(np.argmax(score));key=int(keys[pick]);hz=440*2**((key-69)/12)
    mask=(freq>=hz*.985)&(freq<=hz*1.015);selected=np.flatnonzero(mask);peak=int(selected[np.argmax(mag[mask])])
    # Sub-bin peak estimate gives a useful tuning correction, not a new octave.
    delta=0.
    if 0<peak<len(mag)-1:
        a,b,c=np.log(np.maximum(1e-20,mag[peak-1:peak+2]));delta=.5*(a-c)/max(1e-20,2*b-a-c)*-1
        delta=float(np.clip(delta,-.5,.5))
    measured=(peak+delta)*sr/n;midi=69+12*math.log2(max(1e-5,measured)/440)
    alternative=max((s for j,s in enumerate(unrestricted) if abs(int(keys[j])-key) not in (0,12,24)),default=0)
    confidence=max(0,1-alternative/max(1e-20,score[pick]))
    return key,midi,confidence

def prepare(path,root_class=None):
    sr,x=audio(path)
    if x.shape[1]>2:x=x[:,:2]
    mono=x[:,int(np.argmax(np.mean(x*x,axis=0)))];hop=max(256,int(sr*.04));size=5120
    env=np.sqrt(np.maximum(0,signal.fftconvolve(np.mean(x*x,axis=1),np.ones(max(1,int(sr*.005)))/max(1,int(sr*.005)),mode='same')))
    audible=np.flatnonzero(env>max(1e-5,float(env.max())*.025))
    if not len(audible):raise ValueError('Silent demonstration')
    onset=int(audible[0]);frames=[]
    for start in range(onset,min(len(x)-size,onset+int(sr*8)),hop):
        rms=float(np.sqrt(np.mean(x[start:start+size]**2)))
        if rms<float(env.max())*.16:continue
        key,midi,confidence=frame_pitch(mono[start:start+size],sr,root_class)
        frames.append(dict(start=start,key=key,midi=midi,confidence=confidence,rms=rms))
    if not frames:raise ValueError('No stable analysis frames')
    runs=[];run=[]
    for f in frames:
        if run and (f['start']-run[-1]['start']>hop*1.5 or f['key']!=run[-1]['key']):runs.append(run);run=[]
        run.append(f)
    if run:runs.append(run)
    candidates=[r for r in runs if len(r)>=3 and np.std([f['midi'] for f in r])<.35]
    if not candidates:raise ValueError('No sufficiently stable single-note region; held for manual review')
    chosen=max(candidates,key=lambda r:np.median([f['rms'] for f in r])*(1+.1*min(16,len(r)))/(1+.07*r[0]['start']/sr))
    body=chosen[0]['start'];end=min(chosen[-1]['start']+size,len(x)-1,body+int(sr*1.5))
    start=max(0,onset-int(sr*.0015)) if body-onset<int(sr*.16) else max(0,body-int(sr*.005))
    # Cap attacks preceding a later chosen note; do not retain another phrase.
    start=max(start,body-int(sr*.16));end=max(start+int(sr*.12),end)
    # A repeated same-pitch bass or arp can have a stable fundamental across a
    # whole phrase. Split again at real energy attacks so one playable note
    # cannot conceal the demonstration's rhythm inside its sample loop.
    attack_env=np.sqrt(np.maximum(0,signal.sosfiltfilt(signal.butter(2,25,fs=sr,output='sos'),np.mean(x*x,axis=1))))
    delta=max(1,int(sr*.01));rise=np.zeros(len(env));rise[delta:]=attack_env[delta:]-attack_env[:-delta]
    attacks,_=signal.find_peaks(rise,height=float(env.max())*.18,distance=max(1,int(sr*.055)))
    prior=attacks[(attacks<=body+int(sr*.015))&(attacks>=start)]
    if len(prior):start=max(start,int(prior[-1])-int(sr*.018))
    following=attacks[attacks>max(body+int(sr*.045),start+int(sr*.075))]
    if len(following):end=min(end,int(following[0])-int(sr*.012))
    if end-start<int(sr*.07):raise ValueError('Individual note too short for a clean capture; held for manual review')
    cut=x[start:end].copy();cut-=np.mean(cut,axis=0)*.05
    fade=min(int(sr*.0008),len(cut)//10);cut[:fade]*=np.linspace(0,1,fade)[:,None]
    tail=min(int(sr*.004),len(cut)//10);cut[-tail:]*=np.linspace(1,0,tail)[:,None]
    root=int(chosen[0]['key']);fine=0. if root_class is not None else float(np.median([f['midi'] for f in chosen])-root)
    loop_start=min(len(cut)-int(sr*.06),max(int(sr*.025),body-start+int(sr*.04)))
    loop_end=max(loop_start+2,len(cut)-int(sr*.009))
    confidence=float(np.median([f['confidence'] for f in chosen]));issues=[]
    if confidence<.10:issues.append('Pitch/voicing ambiguity: compare root and chord character before factory selection')
    if len(cut)/sr<.20:issues.append('Short sustain loop: listen for a repeating transient')
    return sr,cut,root,loop_start,loop_end,dict(source_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),source_seconds=len(x)/sr,trim_seconds=start/sr,captured_seconds=len(cut)/sr,root_midi=root,declared_root_class=root_class,tuning_correction_cents=-fine*100,confidence=confidence,source_frame_notes=[dict(time=f['start']/sr,note=f['key'],confidence=f['confidence']) for f in frames],limitations=issues)

def main():
    p=argparse.ArgumentParser();p.add_argument('manifest',type=Path);p.add_argument('out',type=Path);a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True);states=a.out/'states';states.mkdir(exist_ok=True);rows=[];reports=[];rejected=[]
    for i,entry in enumerate(json.loads(a.manifest.read_text())):
        path=Path(entry['result']['path'])
        try:sr,x,root,ls,le,info=prepare(path,entry.get('root_class'))
        except ValueError as exc:rejected.append(dict(source=path.name,reason=str(exc)));continue
        prefix=path.name.upper();cat=entry.get('category','Bass' if prefix.startswith('BASS') else 'Pads' if prefix.startswith('PD_') else 'Plucks' if prefix.startswith(('PL_','ARP_','SEQ_','ACID_')) else 'Leads')
        title=entry.get('title',TITLES[i%len(TITLES)]);peak=float(np.max(np.abs(x)));capture_gain=min(1,.995/max(1e-20,peak));x*=capture_gain;info['capture_gain']=capture_gain
        wav=pcm24(sr,x);xml=ET.Element('PARAMETERS',sampleName='Infinity_'+title.replace(' ','_')+'.wav');mapped=ET.SubElement(xml,'SAMPLE_MAP',version='1');ET.SubElement(mapped,'ASSET',wav=bank.juce_base64(wav))
        ET.SubElement(mapped,'REGION',asset='0',low='0',high='127',velLow='1',velHigh='127',root=str(root),offset='0',end=str(len(x)-1),loopStart=str(ls),loopEnd=str(le),loop='1',tune=str(info['tuning_correction_cents']),volume='0',pan='0')
        raw=ET.tostring(xml,encoding='utf-8');state=states/(str(i+1).zfill(3)+'.sipreset');state.write_bytes(struct.pack('<II',0x21324356,len(raw))+raw+b'\0')
        s=dict(source=3,sampleRoot=60,sampleLoop=1,sampleLoopFade=30,sampleFidelity=1,sampleStereo=1,sampleStart=0,sampleEnd=1,sampleGain=0,osc1Enabled=1,osc1Gain=0,sampleOscEnabled=0,osc2Enabled=0,ampTimed=1,ampLong=0,attack=.22 if cat=='Pads' else .0015,ampDecay=.2 if cat in ('Plucks','Bass') else .6,ampSustain=.14 if cat=='Plucks' else .45 if cat=='Bass' else .85,release=.65 if cat=='Pads' else .09,routeA=int(cat=='Plucks'),cutoff=3400 if cat=='Plucks' else 15000,filterMode=0,res=.12,filterEnvAmount=1.3 if cat=='Plucks' else 0,filterDecay=.13,filterSustain=0,analogueCharacter=.02,labMovement=.015,labWarmth=.08,soundLife=.01,delayEnabled=1,echoMode=2,echoSyncL=4,echoSyncR=5,echoLink=0,echoMix=.07 if cat=='Bass' else .23,delayFeedback=.28,reverbEnabled=1,reverb=.07 if cat=='Bass' else .30 if cat=='Pads' else .24,reverbSize=.67,reverbWetLowGain=-14,delayWetLowGain=-14,eqEnabled=0,presetReferenceGain=0,presetTrim=0,gain=.65)
        s['voiceMode']=1 if cat=='Bass' else 0
        routes=[dict(source=0,target='cutoff',depth=.5),dict(source=0,target='echoMix',depth=-.12),dict(source=0,target='reverb',depth=-.1),dict(source=1,target='chorus',depth=.18),dict(source=2,target='drive',depth=.16)]
        if cat=='Plucks':routes.append(dict(source=0,target='ampSustain',depth=.6))
        row=dict(name=title,category=cat,tags=f'{cat}, Reference Capture, Trance',settings=s,routes=routes,macro_labels=['OPEN','WIDTH','BITE'],sample_state=str(state),sound_quality_revision=1,description='Single-note recording capture with an onset trim and a separate sustain loop. OPEN extends articulation while reducing spatial tails.')
        author(row);payload=bank.patch(row);rows.append(row);reports.append(dict(source=path.name,native_name=title,category=cat,sample_name=xml.get('sampleName'),state_sha256=hashlib.sha256(state.read_bytes()).hexdigest(),payload_sha256=hashlib.sha256(payload).hexdigest(),audio_analysis=info,method='single-note PCM capture, not preset-archive conversion',native_audio='pending',factory_selection='pending'))
    (a.out/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');(a.out/'CAPTURE_LEDGER_PRIVATE.json').write_text(json.dumps(reports,indent=2)+'\n');(a.out/'HELD_FOR_REVIEW.json').write_text(json.dumps(rejected,indent=2)+'\n')
    bank.build(rows,a.out/'Candidates.zip',bank_id='referencecapture0913',bank_name='INFINITY Audio Capture Review')
    print(json.dumps(dict(candidates=len(rows),held_for_manual_review=len(rejected)),indent=2))

if __name__=='__main__':main()
