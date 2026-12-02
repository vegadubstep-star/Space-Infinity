"""Create an individually logged sound/FX plan from fresh native measurements.
No source samples are replaced; start points are evaluated from their actual audio.
"""
import json, math, hashlib, subprocess, collections
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2]
WORK=Path('/workspace/work/overhaul20261202')
selection=json.loads((ROOT/'docs/audit/CURATED_300_CURATION.json').read_text());kept=set(selection['kept_keys'])
rows=[]
for p in sorted(WORK.glob('baseline-*/Measurements.json')):rows+=json.loads(p.read_text())['presets']
assert len(rows)==300 and {r['key'] for r in rows}==kept,'Wait for all 300 baseline renders'
(WORK/'Baseline.json').write_text(json.dumps({'presets':rows},indent=2))
factory=json.loads(((WORK/'Originals/TranceFactoryBank.json') if (WORK/'Originals/TranceFactoryBank.json').exists() else ROOT/'native-vst3/Presets/TranceFactoryBank.json').read_text());meta={'F'+str(i):r for i,r in enumerate(factory['presets'],1001)}
for folder,prefix,file in [('Heritage200','Uuser_heritage200_','Designs.json'),('Lush20','Uuser_lushtrance20_','Designs.json'),('UserVoices093','Uuser_orbitvoices093_','DESIGNS.json')]:
 for r in json.loads(((WORK/'Originals'/(folder+'_Designs.json')) if (WORK/'Originals'/(folder+'_Designs.json')).exists() else ROOT/'native-vst3/Presets'/folder/file).read_text())['presets']:meta[prefix+r['id']]=r
changes={};reviews=[];sample_reviews=[];decoded={}
lead_refs=['System F - Out of the Blue','Gouryella - Gouryella','Rank 1 - Airwave','Above & Beyond - Sun & Moon','Armin van Buuren - Shivers','Cosmic Gate - Exploration of Space','Mauro Picotto - Lizard','Cocooma - District of Power']
for r in rows:
 k=r['key'];s=r['settings'];m=meta.get(k,{});category=r['category'];role=next((x['role'] for x in selection['nearest_retained'] if x['key']==k),category)
 # Stable assignment to an existing family; no random parameter generation.
 ref=m.get('reference') or r.get('reference') or ''
 ref=str(ref);explicit_ref=bool(ref);edit={};reasons=[]
 def put(**values):
  for id,v in values.items():
   if abs(s.get(id,0)-v)>1e-6:edit[id]=v
 def val(id):return edit.get(id,s.get(id,0))
 put(patternMode=0,declickEnabled=1,outputSafety=1,presetReferenceGain=0)
 source=s.get('source',0);ratios=r['phrase']['band_energy_ratios'];low=ratios[0]+ratios[1];mids=ratios[2]+ratios[3]
 # Wet EQ changes only the return; dry fundamentals are preserved.
 if s.get('reverbEnabled',0)>.5:
  put(reverbWetLowFreq=220 if role not in ('Bass','Acid') else 320,reverbWetLowGain=min(-3,s.get('reverbWetLowGain',0)),reverbWetMidFreq=650,reverbWetMidGain=min(-.8,s.get('reverbWetMidGain',0)),reverbWetMidQ=.65)
 if s.get('delayEnabled',0)>.5:
  put(delayWetLowFreq=190 if role not in ('Bass','Acid') else 280,delayWetLowGain=min(-3,s.get('delayWetLowGain',0)),delayWetHighFreq=6500,delayWetHighGain=min(-1,s.get('delayWetHighGain',0)))
 if role=='Bass':
  put(attack=min(.0025,s.get('attack',.001)),release=min(.11,max(.025,s.get('release',.07))),labWarmth=.22,labMovement=0,labVariation=.06,analogueLabEnabled=1,analogueLabRange=1)
  if s.get('chorusEnabled',0)>.5:put(chorus=min(.055,s.get('chorus',0)),dimensionWidth=min(.75,s.get('dimensionWidth',1)))
  if s.get('reverbEnabled',0)>.5:put(reverb=min(.055,s.get('reverb',0)))
  if s.get('delayEnabled',0)>.5:put(echoMix=min(.075,s.get('echoMix',0)),delay=min(.075,s.get('delay',0)))
  if low<.28:
   put(subEnabled=1,subLevel=max(.4 if low<.1 else .28,s.get('subLevel',0)),subWave=0,subOctave=min(0,s.get('osc1Octave',0)),routeSub=0)
   if source!=0:
    put(sampleOscEnabled=1,osc2Enabled=1,osc2Wave=3,osc2Unison=1,osc2Gain=3,osc2Octave=0,osc2Semitone=0,osc2Tune=0,osc2Width=0,routeB=0,subEnabled=0,subLevel=0)
   reasons.append('Measured low-band deficiency: add a centred clean sine fundamental below the harmonic body.')
  if low<.45:
   put(eqEnabled=1,eqMode0=1,eq0Frequency=125,eq0Gain=max(1.5,s.get('eq0Gain',0)),eq0Q=.7071)
  if mids>.78:put(eqEnabled=1,eqMode2=0,eq2Frequency=460,eq2Gain=-1.2,eq2Q=.8)
  reasons.append('Keep dry bass centred, shorten releases and restrict spacious FX to avoid hiding the bottom end.')
  ref=ref or 'JUNO pluck bass / early German hard-trance offbeat bass'
 elif role=='Lead':
  ref=ref or ('Cosmic Gate - Exploration of Space' if 'fm' in m.get('profile','').lower() else 'Mauro Picotto - Proximus' if 'sync' in m.get('profile','').lower() else 'Gouryella - Gouryella')
  put(attack=min(.004,s.get('attack',.002)),release=min(.32,max(.09,s.get('release',.18))),labWarmth=.16,labMovement=.09,labVariation=.12,analogueLabEnabled=1,analogueLabRange=1)
  put(reverbEnabled=1,reverb=min(.17,max(.075,s.get('reverb',.1))),reverbWetLowFreq=240,reverbWetLowGain=-4,reverbWetMidFreq=700,reverbWetMidGain=-1.2,reverbWetMidQ=.7)
  put(delayEnabled=1,echoMode=max(1,s.get('echoMode',2)),echoMix=min(.18,max(.08,s.get('echoMix',.12))),delayFeedback=min(.39,max(.22,s.get('delayFeedback',.28))),delayWetLowFreq=230,delayWetLowGain=-4)
  # Preserve sampled/custom-table identities; change synthesis where the reference
  # calls for a different architecture, rather than repeating a universal supersaw.
  if source==0 and s.get('wave')!=30 and explicit_ref:
   t=ref.lower()
   if 'sandstorm' in t:put(wave=0,osc2Enabled=1,osc2Wave=2,osc2Octave=2,osc2Semitone=7,osc1Unison=1,osc2Unison=1,mix=.48,ampDecay=6,ampSustain=0,release=.025,cutoff=9400,res=.36,filterEnvAmount=.6)
   elif 'better off alone' in t:put(wave=0,osc2Enabled=0,osc1Unison=1,osc1Warp=0,attack=.001,ampSustain=1,release=.03,cutoff=4200,res=.11,filterEnvAmount=1,filterDecay=.09,filterSustain=0,echoMix=.105,reverb=.075)
   elif 'lizard' in t:put(wave=1,osc1Unison=1,cutoff=720,res=.44,filterEnvAmount=3.2,filterDecay=.13,filterSustain=.16,voiceMode=2,glideTime=.028,drive=max(.15,s.get('drive',0)),ampSustain=.62)
   elif 'gouryella' in t:put(wave=0,osc2Enabled=1,osc2Wave=2,osc2Octave=-1,osc1Unison=7,osc2Unison=3,osc1Detune=.18,osc2Detune=.10,mix=.25,cutoff=6100,res=.14,osc1Warp=0,filterEnvAmount=.9,ampSustain=.74)
   elif 'exploration of space' in t:put(wave=3,osc2Enabled=1,osc2Wave=3,osc1Unison=2,osc2Unison=1,osc1Warp=4,osc1WarpAmount=.075,osc1WarpEnvelope=2,cutoff=3400,res=.27,filterEnvAmount=1.8,filterDecay=.22,ampSustain=.64)
   elif 'out of the blue' in t:put(wave=0,osc2Wave=1,osc2Enabled=1,osc1Unison=7,osc2Unison=5,osc1Detune=.14,osc2Detune=.10,mix=.22,cutoff=4100,res=.14,filterEnvAmount=1.6,filterDecay=.26,ampSustain=.72)
   elif 'sun & moon' in t:put(wave=0,osc2Wave=2,osc2Octave=-1,osc1Unison=7,osc2Unison=3,osc1Detune=.19,mix=.24,cutoff=5200,filterEnvAmount=1.3,drive=.11)
   elif 'cocooma' in t:put(filterInputDrive=max(.13,s.get('filterInputDrive',0)),ampSustain=max(.6,s.get('ampSustain',0)),filterEnvAmount=max(.75,s.get('filterEnvAmount',0)),filterDecay=.18,echoMix=.10,reverb=.10)
  if source>=3:
   # Do not high-pass one-shots just to make the wet signal cleaner.
   put(sampleFidelity=1,routeA=0 if s.get('filterEnvAmount',0)==0 else s.get('routeA',1))
  reasons.append('Reference-specific articulation/core, smaller wet returns, controlled analogue colour; retain distinct sample and custom-table identities.')
 elif role=='Pluck' or role=='Arps & Sequences':
  put(attack=min(.003,s.get('attack',.001)),release=min(.28,max(.065,s.get('release',.15))),filterAttack=min(.003,s.get('filterAttack',0)),labWarmth=.12,labMovement=.045,labVariation=.10,analogueLabEnabled=1,analogueLabRange=1)
  put(reverbEnabled=1,reverb=min(.19,max(.11,s.get('reverb',.14))),delayEnabled=1,echoMode=max(1,s.get('echoMode',2)),echoMix=min(.23,max(.13,s.get('echoMix',.17))),delayFeedback=min(.4,max(.24,s.get('delayFeedback',.3))),reverbWetLowFreq=250,reverbWetLowGain=-4,delayWetLowFreq=220,delayWetLowGain=-4)
  if role=='Arps & Sequences':reasons.append('Remove note generation: a playable rhythmic/pluck voice for the customer\'s own MIDI patterns.')
  ref=ref or ('Sasha - Xpander' if 'res' in m.get('profile','').lower() else 'Energy 52 - Cafe del Mar')
  reasons.append('Fast attack, independent filter contour and sync echo, with wet-only low-end control.')
 elif role=='Pads':
  ref=ref or ('Chicane - Saltwater' if 'air' in r['name'].lower() else 'Rank 1 - Airwave')
  put(reverbEnabled=1,reverb=min(.29,max(.19,s.get('reverb',.22))),reverbWetLowFreq=260,reverbWetLowGain=-4.5,reverbWetMidFreq=600,reverbWetMidGain=-1.5,labWarmth=.1,labMovement=.16 if source==0 else 0,labVariation=.15,analogueLabEnabled=1,analogueLabRange=1)
  if source==0:put(chorusEnabled=1,chorusEngine=1,dimensionMode=2,chorus=min(.24,max(.13,s.get('chorus',.17))),dimensionTone=.63)
  if mids>.8:put(eqEnabled=1,eqMode2=0,eq2Frequency=540,eq2Gain=-1.5,eq2Q=.7)
  reasons.append('Airy stereo body, deliberate slow movement and a carved wet midrange; preserve the pad attack and dry body.')
 elif role=='Acid':
  n=sorted(x['key'] for x in rows if x['category']=='Acid').index(k)%8
  put(wave=[31,32,33,34,35,36,0,1][n],osc1Unison=1,voiceMode=2,glideTime=.055,filterMode=6,characterFilterMode=0,cutoff=[180,240,320,410,520,170,280,360][n],res=[.71,.78,.74,.83,.76,.81,.69,.86][n],filterAttack=.001,filterDecay=[.16,.22,.12,.28,.19,.24,.3,.14][n],filterSustain=0,filterEnvAmount=[4.2,3.8,4.8,3.6,4.4,4.6,3.9,4.9][n],ampSustain=.75,attack=.001,release=.045,filterVelocity=1.4,ampVelocity=.25,distEnabled=1,distHQ=1,distHot=1,distType=[0,3,14,17,1,15,9,16][n],distDrive=[.5,.43,.4,.6,.57,.37,.45,.32][n],distInput=[9,12,8,13,10,7,11,6][n],distMix=.7,distFilterPosition=2,distFollowCutoff=1,distFrequency=11500,distFilterMorph=0,reverbEnabled=0,chorusEnabled=0,labWarmth=0,labMovement=0,labVariation=.08,analogueLabEnabled=1,analogueLabRange=1)
  ref=ref or 'Hardfloor - Acperience 1 / TB-303 accent and slide vocabulary'
  reasons.append('Eight deliberately different oscillator/distortion pairings, cutoff-driven resonant envelope and velocity accents; no sequenced notes.')
 elif role=='Choir & Voices':
  put(sampleCloudMix=0,grainSpray=min(.025,s.get('grainSpray',0)),sampleSmear=min(.08,s.get('sampleSmear',0)),labWarmth=.07,labMovement=0,labVariation=.035,analogueLabEnabled=1,analogueLabRange=1,reverbEnabled=1,reverb=min(.21,max(.10,s.get('reverb',.14))),reverbWetLowFreq=210,reverbWetLowGain=-3.5)
  ref=ref or 'Cocooma / German hard-trance sustained choir and choir-stab vocabulary'
  reasons.append('Keep the choir stable: no granular position spray; preserve a steady vowel and place space behind the dry hit.')
 elif role in ('Strings','Piano & Keys','Organ','Mallets'):
  put(labWarmth=.07 if role!='Mallets' else .025,labMovement=0,labVariation=.04,analogueLabEnabled=1,analogueLabRange=1,reverbEnabled=1,reverb=min(.2,max(.065,s.get('reverb',.1))),reverbWetLowFreq=180,reverbWetLowGain=-3)
  if role=='Piano & Keys':ref=ref or 'Robert Miles - Children / classic dream-house piano vocabulary'
  elif role=='Strings':ref=ref or 'Energy 52 - Cafe del Mar / 1990s layered string vocabulary'
  else:ref=ref or 'Korg M1 / 1990s house and trance keyboard vocabulary'
  reasons.append('Preserve the instrument transient, fundamental and dynamic response; add a restrained room/hall behind the dry sound.')
 else:
  put(labWarmth=.06,labMovement=0,labVariation=.04,analogueLabEnabled=1,analogueLabRange=1)
  ref=ref or '1990s trance transition and texture vocabulary'
 # Review actual one-shot starts; candidate offsets can move beyond a noisy
 # attack but may not move into silence or throw away a percussive onset.
 if m.get('sample_file'):
  file=ROOT/m['sample_file']
  if str(file) not in decoded:
   raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(file),'-f','f32le','-ac','1','-ar','48000','-'])
   decoded[str(file)]=np.frombuffer(raw,dtype='<f4')
  x=decoded[str(file)];peak=float(np.max(np.abs(x)));audible=np.flatnonzero(np.abs(x)>max(.0001,peak*.003));onset=int(audible[0]);before=s.get('sampleStart',0);start=max(0,onset-96);why='Preserve the clean source transient with a 2 ms lead-in.'
  if role in ('Choir & Voices','Pads'):
   start=int(before*(len(x)-1));why='Retain the intentionally selected stable sustain segment; disable frantic granular movement.'
  elif len(x)>9600:
   # Score early 40ms windows for fundamental/body and steady energy. A later
   # start is accepted only for a substantial reduction in initial spectral splash.
   def profile(at):
    y=x[at:at+1920]
    if len(y)<1920:return (0,1e20)
    power=np.abs(np.fft.rfft(y*np.hanning(len(y))))**2;hz=np.fft.rfftfreq(len(y),1/48000);body=float(power[(hz>=40)&(hz<2500)].sum()/max(power.sum(),1e-20));rms=float(np.sqrt(np.mean(y*y)))
    return rms,body
   initial_rms,initial_body=profile(start);candidates=[]
   for ms in (10,25,45,70):
    at=onset+ms*48;level,body=profile(at)
    if level>initial_rms*.7 and body>initial_body+.18:candidates.append((body,at))
   if candidates:
    _,start=max(candidates);why='Later early-body window has substantially less noisy upper splash while retaining at least 70% of initial RMS.'
  ratio=min(.9,start/max(1,len(x)-1));ratio=before if abs(ratio-before)<.00005 else ratio;put(sampleStart=ratio)
  if s.get('sampleLoop',0)>.5:put(sampleLoopFade=max(10,min(65,s.get('sampleLoopFade',0))))
  sample_reviews.append({'key':k,'name':r['name'],'file':file.name,'sha256':hashlib.sha256(file.read_bytes()).hexdigest(),'root_midi':m.get('root_midi'),'onset_ms':onset/48,'before_ratio':before,'after_ratio':ratio,'reason':why})
 # Re-author the three very close pairs revealed by native feature screening.
 if k=='F1154':
  put(distMix=1,distInput=14,distDrive=.55)
  reasons.append('Increase transistor saturation so the narrow-pulse acid retains upper harmonics when the cutoff opens.')
 if k=='F1134':
  put(sampleOscEnabled=1,osc2Enabled=1,osc2Wave=2,osc2Unison=1,osc2Gain=-9,osc2Octave=0,routeB=1,cutoff=2400,res=.3,filterEnvAmount=2.3,filterDecay=.21,ampDecay=.28,ampSustain=.05)
  reasons.append('Similarity repair: a darker pulse-and-pizzicato hybrid with a longer pluck contour replaces the nearly identical lute variation.')
 if k=='F1128':
  put(sampleOscEnabled=1,osc2Enabled=1,osc2Wave=1,osc2Unison=3,osc2Detune=.12,osc2Gain=-7,osc2Octave=0,attack=.015,ampDecay=.65,ampSustain=.4,release=.4,cutoff=4500,filterEnvAmount=1.2,filterDecay=.36)
  reasons.append('Similarity repair: a slower choir/saw hybrid articulation separates this voice from the plain choir stab.')
 if k=='Uuser_heritage200_H135':
  put(wave=3,osc2Enabled=1,osc2Wave=3,osc2Octave=1,osc2Gain=-6,mix=.16,osc1Warp=1,osc1WarpAmount=.07,cutoff=3400,res=.16,filterEnvAmount=1.4,filterDecay=.22,ampDecay=.34,ampSustain=0,attack=.001)
  reasons.append('Similarity repair: a triangle/FM pluck replaces the sine duplicate, preserving the clean sine on the other preset.')
 reasons.append('Static loudness/headroom gain will be recalibrated after this sound edit using single notes, repeated notes, chords and macro extremes.')
 changes[k]=edit
 reviews.append({'key':k,'name':r['name'],'role':role,'reference_direction':ref,'reference_status':'Influence / programming direction; no claim of an exact recording match','baseline_low_fraction':low,'baseline_mid_fraction':mids,'changes':edit,'reasons':reasons})
assert all(set(s)<=(set(rows[0]['settings'])|{'distFollowCutoff'}) for s in changes.values()), 'Plan contains an unknown native parameter'
(WORK/'Plan.json').write_text(json.dumps(changes,indent=2))
(WORK/'Review.json').write_text(json.dumps({'reviewed':300,'presets':reviews,'limitations':'Objective balance/headroom checks and researched programming directions do not establish subjective quality or recording-identical sound.'},indent=2))
(WORK/'SampleStarts.json').write_text(json.dumps({'reviewed':len(sample_reviews),'source_audio_unchanged':True,'presets':sample_reviews},indent=2))
print('Planned',len(changes),'presets;',len(sample_reviews),'sample starts;',sum(abs(r['before_ratio']-r['after_ratio'])>1e-6 for r in sample_reviews),'trim changes')
