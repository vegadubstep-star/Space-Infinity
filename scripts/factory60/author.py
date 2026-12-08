"""The new 60-sound bank: explicit musical designs, not renamed old patches."""
from pathlib import Path
import importlib.util,json,math,zipfile,hashlib
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('bank',ROOT/'scripts/anthem-bank/build.py');bank=importlib.util.module_from_spec(spec);spec.loader.exec_module(bank)
rows=[]
def route(source,target,depth,bipolar=False):return dict(source=source,target=target,depth=depth,bipolar=bipolar)
def add(name,category,settings,description,inspiration,*,factory_map=None,macros=None,vibrato=0):
 s=dict(engineMode=0,cleanVCO=1,mix=0,osc1Range=90,osc2Range=80,osc1UnisonMode=1,osc2UnisonMode=1,
        filterMode=1,cutoff=11500,res=.08,levelMatch=0,ampLong=0,ampTimed=1,ampVelocity=.25,ampReleaseCurve=.22,
        analogueCharacter=.045,labWarmth=.06,labMovement=.035,labVariation=.05,soundLife=.025,
        delayEnabled=1,echoMode=2,echoSyncL=4,echoSyncR=4,echoOffsetL=1,echoOffsetR=1.5,echoLink=0,
        delay=.28,echoMix=.18,echoFrequency=6200,echoBandwidth=.6,echoHQ=1,
        reverbEnabled=1,reverb=.22,reverbSize=.65,reverbDamping=.44,reverbWidth=.84,reverbSpace=2,
        delayWetLowFreq=300,delayWetLowGain=-8,delayWetHighFreq=7600,delayWetHighGain=-3,
        reverbWetLowFreq=350,reverbWetLowGain=-10,reverbWetMidFreq=400,reverbWetMidGain=-2.5,reverbWetHighFreq=8500,reverbWetHighGain=-2,
        eqEnabled=1,eqMode0=4,eq0Frequency=36,eq0Q=.7071,eq1Frequency=310,eq1Gain=-1.1,eq1Q=.8,
        eqMode6=2,eq6Frequency=7200,eq6Gain=.7,eq6Q=.7071,
        gain=.55,presetReferenceGain=-3,presetTrim=0,tranceArpNoteMode=1)
 s.update(settings)
 targets=[route(6,'drive',.14),route(6,'filterInputDrive',.08),route(6,'presetTrim',-.045),
          route(7,'osc1Width',.22),route(7,'osc2Width',.2),route(8,'reverb',.24),route(8,'echoMix',.14),
          route(0,'cutoff',.7),route(0,'ampSustain',.55 if s.get('cutoff',11500)<3000 else .12),route(0,'filterEnvAmount',-.07),
          route(0,'echoMix',-.07),route(0,'reverb',-.055),route(0,'drive',.035),
          route(1,'osc1Detune',.11),route(1,'osc2Detune',.09),route(2,'filterInputDrive',.12),route(2,'presetTrim',-.025)]
 if not factory_map and s.get('osc1Unison',1)==1:
  # A single carrier cannot have unison width. Use a genuine symmetric chorus
  # for the Width macro instead of an asymmetric phase subtraction.
  s.update(chorusEnabled=1,chorusEngine=1,chorus=0,dimensionMode=0,dimensionWidth=.75)
  targets += [route(7,'chorus',.19),route(1,'wavetableScan',.065),route(1,'res',.065)]
 if factory_map:
  layer=s.get('sampleOscEnabled',0)
  s.update(source=3,sampleFidelity=1,sampleStereo=1,sampleOscEnabled=layer,sampleLoop=s.get('sampleLoop',0),sampleGain=s.get('sampleGain',-5),routeA=1,routeB=1 if layer else 0)
  # Width must change the sample field, not an oscillator that isn't playing.
  targets=[r for r in targets if not (r['source'] in (1,7) and r['target'].startswith('osc'))]
  targets += [route(7,'sampleSmear',.09),route(1,'sampleDarken',.18),route(1,'reverbDamping',-.15)]
 if vibrato:
  s.update(designerLfo1Enabled=1,designerLfo1Mode=0,designerLfo1Sync=0,designerLfo1Speed=5.15,designerLfo1Mono=1,designerLfo1Delay=.15,designerLfo1Rise=.35,designerLfo1CurveEnabled=1,designerLfo1CurveCount=17)
  for i in range(17):s['designerLfo1X'+str(i)]=i/16;s['designerLfo1Y'+str(i)]=.5+.5*math.sin(2*math.pi*i/16)
  targets.append(route(3,'pitchBend',vibrato/4800,True))
 if macros:
  targets=macros(targets,s)
 s['cutoff']=min(16000,s['cutoff'])
 row=dict(name=name,category=category,creator='Orbital Trance',tags=category.lower()+', factory 60, '+inspiration,
          description=description,settings=s,routes=targets,macro_labels=['OPEN','COLOUR','BODY'],
          sound_quality_revision=1,expression_revision=1,circuit_voicing_revision=1,private_inspiration=inspiration)
 if factory_map:row['factory_map']=factory_map;row['sample_name']='Infinity '+factory_map.removeprefix('Refresh_').removesuffix('60')
 rows.append(row)
# 18 trance leads. Fundamental, pulse content, octave relation, transient and
# unison distribution change between designs; ambience is secondary.
add('Horizon Seven','Leads',dict(wave=0,osc1Unison=7,osc1Detune=.24,osc1Blend=.62,osc1Width=.62,attack=.0012,ampDecay=.6,ampSustain=.88,release=.24),
 'Firm centre and six softly spread saws. OPEN moves the pluck into an anthem; SPACE adds filtered stereo echoes.','JP-8000 seven-saw architecture')
add('Solar Crest','Leads',dict(wave=0,osc1Unison=9,osc1Detune=.34,osc1Blend=.7,osc1Width=.7,cutoff=8900,filterEnvAmount=.4,attack=.002,ampDecay=.9,ampSustain=.92,release=.32,chorusEnabled=1,chorusEngine=1,chorus=.1),
 'Broad outer voices surround a stable middle. Light ensemble and hall, without an octave-down mud layer.','uplifting trance chorus',vibrato=3)
add('Crystal Avenue','Leads',dict(wave=0,osc1Unison=5,osc1Detune=.18,osc2Enabled=1,osc2Wave=1,osc2Unison=3,osc2Octave=1,osc2Gain=-10,osc2Detune=.16,mix=.24,attack=.001,release=.18,cutoff=14500),
 'Five clear saws with a quiet octave-up halo. Fast response for 16th-note melody lines.','bright octave trance')
add('Velvet Skyline','Leads',dict(wave=0,osc1Unison=7,osc1Detune=.28,osc2Enabled=1,osc2Wave=2,osc2Unison=1,osc2Gain=-8,mix=.25,cutoff=7200,attack=.003,release=.28,reverb=.29),
 'Round pulse body under a silky saw cloud; a darker complement to the bright anthem leads.','saw and pulse trance layering',vibrato=2.5)
add('White Satellite','Leads',dict(wave=0,osc1Unison=7,osc1Detune=.31,osc1UnisonMode=2,osc1Blend=.55,cutoff=15800,attack=.001,release=.16,noiseLevel=.007,noiseType=2,filterInputDrive=.03),
 'Airy attack and an exponential detune distribution. Designed to stay articulate in a dense mix.','modern clean supersaw')
add('Golden Hour','Leads',dict(wave=0,osc1Unison=5,osc1Detune=.22,osc2Enabled=1,osc2Wave=3,osc2Unison=1,osc2Gain=-7,mix=.25,cutoff=10500,attack=.004,release=.3,labWarmth=.1,echoMix=.24),
 'Five saws over a pure centre fundamental, with a little circuit warmth.','full-centre euphoric lead',vibrato=4)
add('Opal Cathedral','Leads',dict(wave=0,osc1Unison=7,osc1Detune=.37,osc1Blend=.8,osc1Width=.76,filterMode=4,cutoff=6800,attack=.008,ampDecay=1.1,ampSustain=.9,release=.42,reverb=.32,echoMix=.21),
 'Soft edges and a wide, slow-beating cloud; the long impression comes from the hall rather than 24 overlapping releases.','anthem breakdown saw')
add('Silver Meridian','Leads',dict(wave=1,osc1Unison=5,osc1Detune=.2,osc1Blend=.7,osc1Width=.58,osc2Enabled=1,osc2Wave=1,osc2Unison=3,osc2Gain=-8,mix=.34,cutoff=12500,attack=.0012,release=.2),
 'Pulse focus and a saw sheen, with hollow harmonics distinct from the all-saw leads.','classic square-saw dance lead')
add('Aurora Ribbon','Leads',dict(wave=0,osc1Unison=5,osc1Detune=.27,osc1UnisonMode=4,osc1Blend=.72,cutoff=9800,attack=.004,release=.27,chorusEnabled=1,chorusEngine=1,chorus=.17,dimensionMode=2),
 'Asymmetrical beating and restrained ensemble. Vibrato blooms after the attack.','animated trance saw',vibrato=5)
add('Afterglow Engine','Leads',dict(wave=0,osc1Unison=7,osc1Detune=.19,osc1Width=.54,cutoff=1900,filterEnvAmount=2.5,filterDecay=.28,filterSustain=.12,ampDecay=.45,ampSustain=.54,release=.14,echoMix=.27,reverb=.2),
 'Punchy saw pluck that opens into a full lead. OPEN simultaneously clears some of the echoes.','pluck-to-anthem transition')
add('Prism Union','Leads',dict(wave=0,osc1Unison=3,osc1Detune=.16,osc2Enabled=1,osc2Wave=1,osc2Unison=5,osc2Gain=-3,osc2Tune=4,mix=.43,osc2Width=.65,osc2Detune=.3,cutoff=13200,attack=.001,release=.23,oscMelt=.08),
 'A defined three-voice core meets a broader second oscillator. Gentle melt binds them without excess drive.','dual-oscillator trance stack')
add('Glasswing Motion','Leads',dict(wave=0,osc1Unison=5,osc1Detune=.21,osc1Warp=2,osc1WarpAmount=.16,osc1WarpEnvelope=2,filterDecay=.7,filterSustain=.18,filterEnvAmount=.8,cutoff=9600,attack=.0015,release=.26),
 'A moving sync-like contour brings glassy upper harmonics into a clean saw stack.','subtle warped supersaw',vibrato=2)
add('Summer Relay','Leads',dict(wave=0,osc1Unison=7,osc1Detune=.26,osc1Blend=.45,osc1Width=.55,filterMode=5,cutoff=14500,res=.1,labWarmth=.04,attack=.001,release=.22,echoMix=.23,reverb=.27),
 'Strong central saw with tucked outer voices through the ladder circuit.','warm ladder-filter anthem')
add('North Star Brass','Leads',dict(wave=0,osc1Unison=5,osc1Detune=.15,cutoff=3700,filterEnvAmount=1.2,filterAttack=.012,filterDecay=.38,filterSustain=.45,attack=.009,ampDecay=.55,ampSustain=.8,release=.25,filterInputDrive=.045),
 'A short brass-like opening and a solid centre, for sustained melodic hooks.','analogue brass-envelope trance',vibrato=3.5)
add('Ultraviolet Rise','Leads',dict(wave=0,osc1Unison=5,osc1Detune=.32,osc2Enabled=1,osc2Wave=3,osc2Unison=1,osc2Octave=1,osc2Gain=-12,mix=.23,osc1Warp=1,osc1WarpAmount=.045,cutoff=14600,attack=.001,release=.18),
 'Restrained sine FM adds a bright edge while five detuned saws retain the body.','FM-tinted uplifting saw')
add('Cloud Anthem','Leads',dict(wave=0,osc1Unison=9,osc1Detune=.42,osc1Blend=.64,osc1Width=.79,cutoff=9200,attack=.018,ampDecay=1.2,ampSustain=.9,release=.35,echoMix=.16,reverb=.3),
 'The widest supersaw here, with controlled low mids and a restrained tail.','wide ensemble trance',vibrato=2)
add('Copper Cascade','Leads',dict(wave=1,osc1Unison=3,osc1Detune=.12,osc1Warp=3,osc1WarpAmount=.21,osc2Enabled=1,osc2Wave=1,osc2Unison=3,osc2Gain=-6,mix=.32,cutoff=8100,filterEnvAmount=.6,attack=.001,release=.19),
 'PWM pulse harmonics and a saw overtone layer give the melody a different silhouette.','pulse-width dance hook')
add('Starfall Pluck','Leads',dict(wave=0,osc1Unison=5,osc1Detune=.23,cutoff=1100,filterEnvAmount=3.3,filterDecay=.19,filterSustain=.03,ampDecay=.3,ampSustain=.32,attack=.0009,release=.13,echoMix=.29,reverb=.27),
 'Fast, polished saw pluck with filtered dotted echoes; OPEN raises sustain and lets the lead step forward.','classic trance pluck opening')
# Ten Makina lead designs: distinct source spectra, interval relations and warp.
makina=[
 ('Velocity Arcade',0,5,.21,2,.24,0,1,'sync-edged Spanish rave saw'),
 ('Chrome Whistle',1,3,.09,3,.31,0,0,'hollow pulse Makina hook'),
 ('Terminal Laser',0,3,.12,1,.12,2,1,'octave sine-FM rave lead'),
 ('Neon Catalan',1,5,.18,0,0,0,0,'wide pulse euphoric Makina'),
 ('Motorway Siren',0,5,.28,2,.37,0,1,'hoover-influenced sync motion'),
 ('Prismatic Horn',0,3,.13,0,0,1,0,'saw and square brass hook'),
 ('Turbo Comet',1,3,.17,1,.065,2,1,'bright FM pulse lead'),
 ('Sunburst Circuit',0,7,.33,0,0,0,1,'Makina octave supersaw'),
 ('Flightpath Reed',1,3,.08,3,.12,2,0,'reed-like PWM melody'),
 ('Retro Ignition',0,5,.19,2,.11,1,0,'90s sync-and-pulse dance lead')]
for i,(name,w,n,d,warp,amount,b,octave,ref) in enumerate(makina):
 add(name,'Leads',dict(wave=w,osc1Unison=n,osc1Detune=d,osc1Warp=warp,osc1WarpAmount=amount,osc1WarpEnvelope=2 if i==4 else 0,
     osc2Enabled=1,osc2Wave=b+1,osc2Unison=1,osc2Octave=octave,osc2Gain=-9-i%3,mix=.26,
     cutoff=[9800,6800,13600,11200,7800,5500,12400,10400,4300,9000][i],filterEnvAmount=.5+i%3*.35,filterDecay=.2+i*.025,filterSustain=.2,
     attack=.0012,ampDecay=.35+i*.04,ampSustain=.75,release=.14+i%3*.03,echoMix=.2+i%3*.025,reverb=.19+i%4*.02,
     pitchEnvAmount=1.8 if i==4 else 0,pitchEnvDecay=.07,distEnabled=i in (2,4,6),distType=0,distDrive=.22,distMix=.15,drive=.035),
     'Focused and punchy, with its own harmonic source and controlled ambience. OPEN brightens the melody while reducing wet clutter.',ref,vibrato=3 if i in (1,8) else 0)
# Eight dedicated stabs; each has a separate spectral/interval/percussive role.
stabs=[
 ('Rave Geometry',0,3,7,.17,1250,3.1,.21,'fifth-stack Makina stab'),
 ('Warehouse Organ',1,1,12,.03,4800,.6,.3,'organ-like octave rave stab'),
 ('Diamond Signal',0,5,0,.25,2200,2.3,.16,'detuned saw hard-trance stab'),
 ('Acid Knuckle',0,1,0,0,650,4.3,.13,'resonant acid bass stab'),
 ('Pulse Hammer',1,3,7,.12,1900,2.7,.18,'pulse fifth hard-dance stab'),
 ('Metal Arcade',2,1,19,0,11000,0,.22,'FM bell-like Makina stab'),
 ('Rebound Circuit',0,3,12,.19,900,3.5,.26,'octave sync rave stab'),
 ('Chapel Chord',0,3,7,.14,3400,1.3,.34,'brass-choir hybrid rave stab')]
for i,(name,w,n,semi,d,fc,env,dec,ref) in enumerate(stabs):
 add(name,'Stabs',dict(wave=w,osc1Unison=n,osc1Detune=d,osc2Enabled=1,osc2Wave=(3 if i==5 else 1),osc2Unison=1,osc2Semitone=semi%12,osc2Octave=semi//12,osc2Gain=-7,mix=.3,
     cutoff=fc,filterMode=6 if i==3 else 1,res=.65 if i==3 else .12,filterEnvAmount=env,filterDecay=dec,filterSustain=0,
     osc1Warp=1 if i==5 else 2 if i==6 else 0,osc1WarpAmount=.32 if i==5 else .22 if i==6 else 0,
     attack=.001,ampDecay=dec,ampSustain=.03,release=.09,ampVelocity=.35,echoMix=.13,reverb=.18,
     distEnabled=i==3,distDrive=.56,distMix=.65,distFollowCutoff=1,filterInputDrive=.12 if i==3 else .025),
     'A dedicated short-note sound. BODY adds harmonic bite, SPACE fills the gap between stabs, and OPEN extends it into a playable tone.',ref)
# Exactly five piano designs, all based on the new multi-zone grand recordings.
for name,desc,ref,params in [
 ('Concert Halo','Natural grand, expressive velocity layers and a clean concert-hall tail.','lush acoustic grand',dict(cutoff=18000,ampSustain=1,ampDecay=3,release=.3,reverb=.25,echoMix=.07,ampVelocity=.7)),
 ('Dream Boulevard','Bright dream-trance piano with gentle hall and dotted echoes.','Robert Miles Children-inspired dream piano',dict(cutoff=14500,ampSustain=1,ampDecay=2.2,release=.28,reverb=.32,echoMix=.22,eq1Frequency=360,eq1Gain=-2,eq6Gain=1.5,ampVelocity=.58)),
 ('Detroit Porcelain','Percussive minor-chord piano for hypnotic Detroit-style repetition; restrained grit and short room.','Jeff Mills-influenced percussive techno piano; not a claim about the original The Bells instrument',dict(cutoff=8500,ampDecay=.36,ampSustain=.22,release=.085,reverb=.12,reverbSpace=0,echoMix=.12,echoSyncL=3,echoSyncR=3,filterInputDrive=.03,drive=.06,ampVelocity=.4)),
 ('Ivory Coastline','Soft lower velocity layers, relaxed room and softened top end for chilled trance.','intimate chilled-trance piano',dict(cutoff=7900,ampSustain=1,ampDecay=2.5,release=.4,reverb=.28,echoMix=.14,eq6Gain=-1.5,ampVelocity=.82)),
 ('Rave Conservatoire','Bright, tight house/trance piano for rhythmic chord riffs; clear low mids and balanced stereo delay.','classic dance piano stab',dict(cutoff=17200,ampDecay=.65,ampSustain=.52,release=.16,reverb=.18,echoMix=.17,eq1Gain=-2.1,eq6Gain=2,ampVelocity=.52)),
]:
 def piano_macros(targets,s):
  targets=[r for r in targets if r['source'] not in (0,1,2)]
  return targets+[route(0,'cutoff',.13),route(0,'eq5Gain',.15),route(1,'ampVelocity',.16),route(1,'release',.018),route(2,'filterInputDrive',.07),route(2,'presetTrim',-.015)]
 add(name,'Piano & Keys',dict(attack=.0012,sampleLoop=0,sampleGain=-4,eqMode5=2,eq5Frequency=2500,eq5Gain=-.5,**params),desc,ref,factory_map='Refresh_Intimate60' if name=='Ivory Coastline' else 'Refresh_Keys_01' if name=='Rave Conservatoire' else 'Refresh_Concert60',macros=piano_macros)
 rows[-1]['macro_labels']=['TONE','TOUCH','BODY']
# Nineteen further instruments: 10 multi-recorded acoustic designs and nine
# physical/oscillator instruments. No commercial ROM or unlicensed downloads.
for name,bankmap,ref,params in [
 ('Silver Harp','Harp','VSCO multi-zone concert harp',dict(cutoff=18000,ampSustain=1,release=.28,reverb=.32,echoMix=.19)),
 ('Glass Harbour','Harp','chilled trance harp pluck',dict(cutoff=7800,ampDecay=.48,ampSustain=.2,release=.18,reverb=.3,echoMix=.28)),
 ('Amber Marimba','Marimba','VSCO multi-zone marimba',dict(cutoff=14500,ampSustain=1,release=.19,reverb=.18,echoMix=.1)),
 ('Forest Mallet','Marimba','warm resonant mallet trance',dict(cutoff=3900,ampDecay=.35,ampSustain=.08,release=.12,reverb=.25,echoMix=.23,sampleOctave=-1)),
 ('Breath of Dawn','Flute','VSCO non-vibrato flute',dict(cutoff=17000,attack=.018,ampSustain=1,release=.22,reverb=.28,echoMix=.12)),
 ('Bamboo Horizon','Flute','chilled-trance flute phrase',dict(cutoff=8200,attack=.009,ampDecay=.65,ampSustain=.5,release=.2,reverb=.32,echoMix=.26)),
 ('Chamber Reed','Oboe','VSCO lyrical oboe',dict(cutoff=11000,attack=.025,ampSustain=1,release=.2,reverb=.27,echoMix=.1)),
 ('Reed Lantern','Oboe','short reed-like dance pluck',dict(cutoff=6400,attack=.0015,ampDecay=.23,ampSustain=.05,release=.1,reverb=.2,echoMix=.24)),
 ('Pizzicato Ember','Cello','VSCO pizzicato cello section',dict(cutoff=12500,ampSustain=1,release=.16,reverb=.2,echoMix=.08,eq0Frequency=28)),
 ('Chamber Steps','Cello','chilled dance pizzicato',dict(cutoff=6100,ampDecay=.33,ampSustain=.12,release=.13,reverb=.29,echoMix=.22,sampleOctave=1)),
]:
 add(name,'Instruments',dict(sampleGain=-5,ampVelocity=.55,**params),'A key-mapped acoustic instrument with a clean start, preserved transient and purpose-built ambience.',ref,factory_map='Refresh_'+bankmap+'60',vibrato=6 if name=='Bamboo Horizon' else 0)
add('Nylon Moon','Instruments',dict(attack=.001,cutoff=15000,ampSustain=1,release=.22,reverb=.23,echoMix=.18,sampleGain=-4,ampVelocity=.62),
 'Multi-zone nylon guitar, keeping the plucked string character across the keys.','CC0 nylon acoustic guitar',factory_map='Nylon')
add('Aegean Strings','Instruments',dict(wave=48,osc1Unison=1,cutoff=13800,attack=.001,ampDecay=1.7,ampSustain=.12,release=.16,reverb=.26,echoMix=.24),
 'Plucked-string harmonic spectrum, bright and precise with a long filtered echo.','plucked string harmonic synthesis')
add('Celestial Tines','Instruments',dict(wave=50,osc1Unison=1,cutoff=15500,attack=.001,ampDecay=1.3,ampSustain=.1,release=.19,reverb=.3,echoMix=.2),
 'Tine-like upper harmonics and a gentle transient for melodic chilled trance.','electric keyboard harmonic synthesis')
add('Mercury Bell','Instruments',dict(wave=20,osc1Unison=1,osc2Enabled=1,osc2Wave=3,osc2Unison=1,osc2Semitone=6,osc2Gain=-15,mix=.22,osc1Warp=1,osc1WarpAmount=.09,cutoff=16000,attack=.001,ampDecay=2,ampSustain=.04,release=.2,reverb=.32,echoMix=.17),
 'Clear, inharmonic bell spectrum with warm hall diffusion.','FM and inharmonic bell synthesis')
add('Blue Drawbars','Instruments',dict(wave=18,osc1Unison=1,cutoff=12000,attack=.002,ampDecay=.4,ampSustain=.95,release=.09,reverb=.16,echoMix=.1,chorusEnabled=1,chorusEngine=1,chorus=.12),
 'Stable harmonic drawbars, tight key-off and subtle rotating ensemble.','additive organ synthesis')
add('Glass Courtyard','Instruments',dict(wave=19,osc1Unison=1,cutoff=16000,attack=.0012,ampDecay=.85,ampSustain=.05,release=.14,reverb=.26,echoMix=.25),
 'Small struck-glass voice, with a clear attack and softened delay repeats.','struck mallet synthesis')
add('Copper Tines','Instruments',dict(wave=50,osc1Unison=1,osc2Enabled=1,osc2Wave=3,osc2Unison=1,osc2Gain=-8,mix=.32,osc1Warp=1,osc1WarpAmount=.08,cutoff=6400,attack=.002,ampDecay=1.8,ampSustain=.12,release=.22,reverb=.2,echoMix=.13,drive=.035),
 'FM-tinted tines with a strong sine centre and a soft upper edge.','warm electric keyboard synthesis')
add('Sunroom Clavinet','Instruments',dict(wave=49,osc1Unison=1,cutoff=9100,attack=.0008,ampDecay=.25,ampSustain=.04,release=.075,reverb=.12,echoMix=.1,filterInputDrive=.04),
 'Tight, wiry pluck with a restrained room for syncopated riffs.','clavinet-like plucked harmonic spectrum')
add('Cathedral Brass','Instruments',dict(wave=0,osc1Unison=3,osc1Detune=.08,cutoff=2700,filterEnvAmount=1.5,filterAttack=.02,filterDecay=.5,filterSustain=.4,attack=.014,ampDecay=.7,ampSustain=.8,release=.24,reverb=.29,echoMix=.1),
 'Controlled brass swell and a full fundamental, with a bright breath of harmonics.','subtractive brass synthesis')
# Refinements after the first native similarity/phase/macro review.
changes={
 'Velocity Arcade':dict(wave=44,osc1Unison=3,osc1WarpAmount=.34),
 'Cloud Anthem':dict(wave=42,osc1Unison=7,osc1Detune=.38,osc2Enabled=1,osc2Wave=1,osc2Unison=1,osc2Octave=1,osc2Gain=-9,mix=.23),
 'Neon Catalan':dict(wave=47,osc1Unison=3,osc1Warp=3,osc1WarpAmount=.24,osc2Semitone=7),
 'Retro Ignition':dict(wave=31,osc1Unison=3,osc1WarpAmount=.28,filterMode=5,cutoff=4100,res=.23,filterEnvAmount=1.6,filterInputDrive=.04),
 'Prismatic Horn':dict(wave=16,attack=.003,cutoff=4000),
 'Summer Relay':dict(wave=6),
 'Flightpath Reed':dict(wave=13),
 'Afterglow Engine':dict(levelMatch=1),
 'Starfall Pluck':dict(levelMatch=1,wave=47),
 'Rave Conservatoire':dict(sampleOscEnabled=1,osc2Enabled=1,osc2Wave=3,osc2Unison=1,osc2Gain=-12,routeB=1),
 'Detroit Porcelain':dict(sampleOscEnabled=1,osc2Enabled=1,osc2Wave=4,osc2Unison=1,osc2Octave=1,osc2Gain=-15,routeB=1),
}
for row in rows:
 row['settings'].update(changes.get(row['name'],{}))
 row['routes']=[r for r in row['routes'] if not (r['source']==0 and r['target']=='filterEnvAmount')]
 amount=row['settings'].get('filterEnvAmount',0)
 if amount>0:row['routes'].append(route(0,'filterEnvAmount',-amount/(bank.INVENTORY['filterEnvAmount']['maximum']-bank.INVENTORY['filterEnvAmount']['minimum'])))
 if row['category']=='Instruments':row['macro_labels'][0]='FOCUS'
 if row['name']=='Rave Conservatoire':
  row.pop('factory_map',None);row['sample_state']='native-vst3/Presets/Factory60/Instruments/Infinity_Digital_Piano.sipreset'
 if row['name']=='Cloud Anthem':row['description']='A hollow saw cloud with a bright octave halo; long ambience comes from the hall rather than excessive voice tails.'
 if row['name']=='Ivory Coastline':row['description']='Soft-strike grand recordings across the key zones, with expressive amplitude response and a relaxed room for chilled trance.'
 if row['name']=='Rave Conservatoire':row['description']='Bright digital piano recordings, tightly shaped for rhythmic house and trance chord riffs.'
 if row['name']=='Detroit Porcelain':row['description']='Percussive grand piano and a restrained octave triangle layer, with short-room ambience for hypnotic techno repetition.'
assert len(rows)==60,len(rows)
assert len({r['name'] for r in rows})==60
assert sum(r['category']=='Piano & Keys' for r in rows)==5
out=ROOT/'native-vst3/Presets/Factory60'
(out/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n')
bank.build(rows,out/'Infinity_Factory_60.zip',True,bank_id='factory60',bank_name='INFINITY Factory 60')
with zipfile.ZipFile(out/'Infinity_Factory_60.zip') as z:catalog=json.loads(z.read('Bank.json'))
(out/'Catalogue.json').write_text(json.dumps(catalog,indent=2)+'\n')
print({c:sum(r['category']==c for r in rows) for c in sorted({r['category'] for r in rows})})
