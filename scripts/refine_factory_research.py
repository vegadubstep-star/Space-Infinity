import copy, collections, csv, hashlib, io, json, math, re, struct, sys, zipfile, zlib
from pathlib import Path
from xml.etree import ElementTree as ET

BASE=Path(sys.argv[1]) if len(sys.argv)>1 else Path('Space-Infinity-0.9.22-Windows-x64.zip')
OUT=Path(sys.argv[2]) if len(sys.argv)>2 else Path('trance-research/Space-Infinity-Factory-Research-Edition.zip')
OUT.parent.mkdir(parents=True,exist_ok=True)
ALPH='.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+'
def decode(s):
    n,t=s.split('.',1); return sum(ALPH.index(c)<<(6*i) for i,c in enumerate(t)).to_bytes(int(n),'little')
def encode(b):
    i=int.from_bytes(b,'little');return str(len(b))+'.'+''.join(ALPH[(i>>(6*j))&63] for j in range((len(b)*8+5)//6))
def unpack(b):
    assert b[:4]==b'VC2!' and len(b)==struct.unpack('<I',b[4:8])[0]+9 and b[-1]==0
    return ET.fromstring(b[8:-1])
def pack(r):
    b=ET.tostring(r,encoding='utf-8',xml_declaration=True)
    return b'VC2!'+struct.pack('<I',len(b))+b+b'\0'
def rack_read(r):return unpack(zlib.decompress(decode(r.get('spaceStackRack'))))
def rack_write(r,fx):r.set('spaceStackRack',encode(zlib.compress(pack(fx))))
def params(r):return {p.get('id'):p for p in r.findall('PARAM')}
def v(p,k):return float(p[k].get('value'))
def value(p,k,x):
    assert k in p,k;assert math.isfinite(x);p[k].set('value',format(x,'.8g'))
def edit(r,settings):
    p=params(r)
    for k,x in settings.items(): value(p,k,x)
def sh(b):return hashlib.sha256(b).hexdigest()
def layer_count(r):
    p=params(r);return sum(int(v(p,f'osc{i}Unison')) if v(p,f'osc{i}Enabled')>.5 else 0 for i in (1,2))
def rack_map(fx):return {p.get('id'):p for p in fx.findall('PARAM')}
def rack_set(r,fx,slot,key,x):
    k=f'S{slot+1}_{key}'
    p=rack_map(fx);p.setdefault(k,ET.SubElement(fx,'PARAM',id=k,value='0')) if k not in p else None
    value(p,k,x)
    # Mirror the nested rack into the host-exposed parameter state.
    pp=params(r)
    if 'SS_'+k in pp:value(pp,'SS_'+k,x)
def fx_params(r,fx,typ,conf):
    for slot in fx.find('Chain'):
        if int(slot.get('type'))==typ:
            for field,x in conf.items():rack_set(r,fx,int(slot.get('id')),field,x)
def rack_slot(r,fx,typ):return next((int(s.get('id')) for s in fx.find('Chain') if int(s.get('type'))==typ),None)
def audit_row(r,old,x):
    return {'id':x['id'],'name':x['name'],'category':x['category'],'old_osc_voices':layer_count(old) if old is not None else 0,'new_osc_voices':layer_count(r)}
with zipfile.ZipFile(BASE) as outer, zipfile.ZipFile(io.BytesIO(outer.read('Space-Infinity-Factory-Batch.zip'))) as orig:
    bank=json.loads(orig.read('Bank.json')); input_rows=bank['presets']; original={x['name']:(x,orig.read(x['file'])) for x in input_rows}
    assert all(sh(b)==row['sha256'] for row,b in original.values())

rows=[];changed=[];payload={};audit=[]
for row,b in original.values():
    r=unpack(b);old=copy.deepcopy(r);p=params(r);cat=row['category'];name=row['name'];changes=[]
    def setp(k,x,why):
        before=v(p,k)
        if abs(before-x)>1e-6:
            value(p,k,x);changes.append(f'{k}: {before:.5g} -> {x:.5g} ({why})')
    def bound(k,lo,hi,why):setp(k,max(lo,min(hi,v(p,k))),why)
    fx=rack_read(r); oldfx=ET.tostring(fx)
    def fxbound(typ,field,lo,hi,why):
        for slot in fx.find('Chain'):
            if int(slot.get('type'))!=typ:continue
            i=int(slot.get('id'));key=f'S{i+1}_{field}';q=rack_map(fx)
            if key not in q:continue
            before=v(q,key);after=max(lo,min(hi,before))
            if abs(after-before)>1e-6:
                rack_set(r,fx,i,field,after);changes.append(f'rack {key}: {before:.5g} -> {after:.5g} ({why})')
    # Preserve custom waves, all existing index keys, patterns and performance mappings.
    # Source APVTS range; legal cutoff prevents silently clamped import settings.
    bound('cutoff',80,16000,'verified engine cutoff range')
    if cat=='Bass':
        if name in ('Backroom Pressure','Magnetic Wake','Tunnel Runner'):setp('voiceMode',1,'single-note bass avoids stacked releases')
        if name in ('Backroom Pressure','Floor Current','Gearshift Low','Piston Roll','Pressure Buffer','Tunnel Runner'):
            bound('attack',.003,.009,'fast but de-clicked attack')
            bound('release',.045,.085,'space before following 160 BPM kick')
            if name=='Piston Roll':
                setp('osc1Octave',-1,'avoid infrasonic fundamental from typical bass MIDI')
                setp('osc1Unison',3,'economical primary stack');setp('osc2Unison',1,'centered support layer')
            if name=='Gearshift Low':setp('osc1Width',.22,'low-mid focus')
        if name in ('Backroom Pressure','Piston Roll','Gearshift Low','Magnetic Wake'):bound('osc1Width',0,.28,'stable bass centre')
        fxbound(9,'fx9p11',0,10,'keep rhythmic bass dry')
        fxbound(10,'fx10p14',0,3.5,'avoid low frequency wash')
    elif cat=='Acid':
        # Preserve intentionally wide, special-effect acid variants, but reserve them for leads.
        setp('voiceMode',2,'legato slide response')
        bound('glideTime',.04,.105,'playable slide between overlapping notes at dance tempos')
        bound('release',.04,.115,'articulation in 16th note passages')
        bound('filterVelocity',.24,1.25,'accent velocity moves cutoff')
        if name in ('Anode Rush','Corrosive Line','Crosswired Acid','Diode Run','Double Voltage','Mercury Bend','Relay Venom','Voltaic Trace'):
            bound('filterDecay',.13,.38,'shorter resonant envelope sweep')
            bound('ampDecay',.12,.55,'faster movement')
        if name in ('Motor Current','Overload Transit'):
            setp('osc1Unison',3,'reduce broad acid oscillator work without removing stereo variant')
            bound('osc2Unison',1,2,'controlled secondary stack')
        fxbound(9,'fx9p11',0,17,'retain dry acid attack')
        fxbound(10,'fx10p14',0,8,'less washed out acid')
    elif cat=='Lead':
        if name in ('Silver Relay','Sky Furnace','Entry Vector','Railline Spark','Rhine Voltage','Vapor Transit'):
            # Only limit heavy double stacks; preserve the main seven-voice oscillator.
            if layer_count(r)>10:
                weaker=1 if v(p,'osc1Gain')<v(p,'osc2Gain') else 2
                bound(f'osc{weaker}Unison',1,3,'reduce quieter secondary unison work')
            for i in (1,2):
                if v(p,f'osc{i}Enabled') and v(p,f'osc{i}Unison')>=5:
                    bound(f'osc{i}Width',.3,.74,'retain mono center')
                    bound(f'osc{i}Rand',.2,.6,'natural phase offsets')
            if name=='Silver Relay':setp('osc2Width',.19,'center rounded harmonic layer')
        if name in ('Fast Forward','Rhine Voltage','Serpent Line','Obsidian Current','Railline Spark'):
            bound('release',.06,.26,'avoid overlapping fast phrase tails')
        fxbound(10,'fx10p14',0,27,'lead stays forward in the mix')
    elif cat=='Pluck':
        if name in ('Amber Drop','Copper Houses','Encoded Beacon','Empty Lantern','Saltlight Keys','Sundial Touch'):
            bound('ampSustain',0,.19,'pluck decays rather than sustaining as lead')
            bound('ampDecay',.15,.46,'musical pluck envelope')
            bound('release',.08,.25,'tight onset and clean tails')
            bound('filterDecay',.09,.35,'audible transient sweep')
        if name in ('Arc Ignition','Fifth Collision','Dusk Arp','Amber Drop','Copper Houses','Encoded Beacon'):
            if layer_count(r)>7:
                weaker=1 if v(p,'osc1Gain')<v(p,'osc2Gain') else 2
                bound(f'osc{weaker}Unison',1,3,'lighter fast chord stack')
        fxbound(10,'fx10p14',0,25,'preserve pluck articulation')
        fxbound(9,'fx9p11',0,24,'controlled echo')
    elif cat=='Stabs':
        bound('ampSustain',0,.12,'short chord-hit envelope')
        bound('ampDecay',.12,.36,'fit fast syncopation')
        bound('release',.04,.20,'retain punch')
        bound('filterDecay',.085,.28,'filter transient follows hit')
        fxbound(10,'fx10p14',0,16,'stab remains dry-forward')
        fxbound(9,'fx9p11',0,23,'space without losing transient')
    elif cat=='Pads':
        # PadEnvelopeRange multiplies attack/release by 12. Work in effective seconds.
        scale=12 if v(p,'padEnvelopeRange')>.5 else 1
        if name in ('Analog Stratus','Convergence','Eighth Light','First Light','Glacial Beam','Glass Sanctuary','Living Current','Midnight Carrier','Silicate Air','Silk Foundry','Soft Apparition','Velvet Atlas','Wide Horizon'):
            bound('attack',.12/scale,.7/scale,'avoid abrupt attack on sustained chord')
            bound('release',.45/scale,2.0/scale,'musical chord crossfade')
        if name=='Afterimage Vault':bound('release',.6/scale,2.2/scale,'limit long release voice overlap')
        if name=='Ice Cathedral':setp('release',1.25/scale,'give choir/string pad space')
        if name in ('Crimson Orbit','Living Current','Open Water','Silk Foundry','Wide Horizon'):
            if layer_count(r)>10:
                weaker=1 if v(p,'osc1Gain')<v(p,'osc2Gain') else 2
                bound(f'osc{weaker}Unison',1,3,'reduce quieter pad oscillator load')
        fxbound(10,'fx10p14',0,30,'avoid excessive wet dominance; long tail remains available on macro')
    elif cat=='Arps & Sequences':
        bound('release',.045,.15,'fewer overlapping voices at 160 BPM')
        if layer_count(r)>9:
            weaker=1 if v(p,'osc1Gain')<v(p,'osc2Gain') else 2
            bound(f'osc{weaker}Unison',1,3,'lighter step-sequence polyphony')
        fxbound(9,'fx9p11',0,22,'keep step rhythm clear')
    if ET.tostring(fx)!=oldfx:rack_write(r,fx)
    x=copy.deepcopy(row)
    if changes:
        x['previous_sha256']=row['sha256'];b2=pack(r);x['sha256']=sh(b2); changed.append(name)
    else:b2=b
    a=audit_row(r,old,x);a.update(status='adjusted' if changes else 'unchanged',changes='; '.join(changes));audit.append(a)
    payload[x['file']]=b2;rows.append(x)

# Deliberately voiced new originals, not randomised variations or copies of named third-party patches.
# Template supplies compatible state scaffolding and real rack structure; all core sound controls below
# are deliberately reset/set, with category-specific envelope, tone, register and modulation.
def new(preset_id,name,cat,template,description,settings,delay=None,verb=None,chorus=None,macro2=None,mod=None):
    row,b=original[template];r=unpack(b);p=params(r)
    common=dict(wave=0,osc2Wave=1,osc1Enabled=1,osc2Enabled=1,source=0,engineMode=0,cleanVCO=1,modernUnison=1,manualUnison=1,ensembleUnison=1,
        osc1Octave=0,osc2Octave=0,osc1Semitone=0,osc2Semitone=0,osc1Tune=0,osc2Tune=0,osc1Unison=1,osc2Unison=1,
        osc1Range=18,osc2Range=12,osc1Detune=.24,osc2Detune=.18,osc1Width=0,osc2Width=0,osc1Blend=.72,osc2Blend=.72,
        osc1PhaseReset=1,osc2PhaseReset=1,osc1Rand=.04,osc2Rand=.04,osc1Phase=.05,osc2Phase=.28,
        osc1UnisonMode=1,osc2UnisonMode=1,osc1Stack=0,osc2Stack=0,osc1Gain=-5,osc2Gain=-11,
        osc1Warp=0,osc2Warp=0,osc1WarpAmount=0,osc2WarpAmount=0,osc1WarpEnvelope=0,osc2WarpEnvelope=0,
        wavetableScan=0,osc2WTPos=0,osc1WTSpread=0,osc2WTSpread=0,oscMelt=0,
        subEnabled=0,subLevel=0,subWave=0,subOctave=-1,subPan=0,noiseLevel=0,routeSub=0,routeA=1,routeB=1,routeNoise=1,
        gain=.58,presetTrim=-2,lowWeight=.06,drive=.015,filterInputDrive=.10,cutoff=2200,res=.14,filterMode=0,filterEnvAmount=1.1,filterAttack=.003,filterDecay=.18,filterSustain=.1,filterRelease=.10,filterVelocity=.3,ampVelocity=.25,
        ampTimed=1,ampLong=0,padEnvelopeRange=0,attack=.004,ampDecay=.25,ampSustain=.7,release=.11,ampAttackCurve=-.18,ampDecayCurve=-.25,ampReleaseCurve=.25,
        voiceMode=0,glideTime=0,soundLife=.11,analogueCharacter=.20,analogueUpgrade=0,analogueLabEnabled=0,
        pitchEnvAmount=0,patternMode=0,tranceArpEnabled=0,designerLfo1Enabled=0,designerLfo2Enabled=0,designerLfo3Enabled=0,freeMacro0=0,freeMacro1=0,freeMacro2=0)
    common.update(settings)
    if cat in ('Lead','Pads'):
        for i in (1,2):
            if common[f'osc{i}Unison']>=3:
                common[f'osc{i}PhaseReset']=0
                common[f'osc{i}Rand']=max(.25,common[f'osc{i}Rand'])
    edit(r,common)
    # Clear template performance routes, then deliberately wire controls.
    for k in list(r.attrib):
        if re.match(r'(?:lfoFlexTarget|freeMacroTarget|ampFlexTarget|macroFlexTarget)\w*',k):r.attrib.pop(k)
    r.set('presetDisplayName',name);r.set('presetKey','Uuser_OT_Factory_Batch_'+preset_id)
    r.set('creator','Orbital Trance');r.set('tags', 'Orbital Originals, Research Edition, '+cat+', Trance, Hard Trance, Techno')
    r.set('factoryReference','Original Infinity design');r.set('factoryDescription',description)
    r.set('macroLabel0','TONE');r.set('macroLabel1','EDGE');r.set('freeMacroTarget0_0','cutoff');r.set('freeMacroTarget1_0','filterInputDrive')
    edit(r,{'freeMacroDepth0_0':.18,'freeMacroDepth1_0':.14})
    fx=rack_read(r)
    if delay is not None:
        assert rack_slot(r,fx,9) is not None
        dm,feedback,div=delay
        fx_params(r,fx,9,{'fx9p4':div,'fx9p5':div,'fx9p6':feedback,'fx9p7':1,'fx9p11':dm,'fx9p13':-4,'fx9p18':260,'fx9p19':7800})
    if verb is not None:
        assert rack_slot(r,fx,10) is not None
        mix,decay,pre=verb
        fx_params(r,fx,10,{'fx10p3':pre,'fx10p4':decay,'fx10p14':mix,'fx10p15':-4,'fx10p18':240,'fx10p20':260,'fx10p21':10500})
    if chorus is not None:
        assert rack_slot(r,fx,1) is not None
        fx_params(r,fx,1,{'mix':chorus,'width':98,'rate':.24})
    if macro2:
        label,target,depth=macro2
    elif rack_slot(r,fx,10) is not None:
        label,target,depth='SPACE',f'SS_S{rack_slot(r,fx,10)+1}_fx10p14',.15
    elif rack_slot(r,fx,9) is not None:
        label,target,depth='ECHO',f'SS_S{rack_slot(r,fx,9)+1}_fx9p11',.15
    else:label,target,depth='BODY','lowWeight',.12
    r.set('macroLabel2',label);r.set('freeMacroTarget2_0',target);edit(r,{'freeMacroDepth2_0':depth})
    if mod:
        target,speed,depth=mod
        edit(r,{'designerLfo1Enabled':1,'designerLfo1Speed':speed,'designerLfo1Sync':0,'lfoFlexDepth0_0':depth})
        r.set('lfoFlexTarget0_0',target)
    rack_write(r,fx); data=pack(r)
    x=dict(id=preset_id,file=f'Presets/{preset_id}.sipreset',name=name,category=cat,tags=r.get('tags'),sha256=sh(data))
    rows.append(x);payload[x['file']]=data
    a=audit_row(r,None,x);a.update(status='new original',changes=description);audit.append(a)

# Hard trance: defined center oscillator and deliberately varied detuning/intervals, not maximum stacks.
new('B001','Apex Meridian','Lead','Silver Relay','Main-stage hard trance lead: seven saws with a focused same-octave rounded saw, midrange bite and dotted echo.',dict(osc1Unison=7,osc1Range=34,osc1Detune=.41,osc1Width=.68,osc1Rand=.46,osc1Gain=-3,osc2Wave=7,osc2Gain=-9,cutoff=7200,filterMode=4,filterEnvAmount=.55,res=.10,filterInputDrive=.18,ampSustain=.84,release=.18,ampDecay=.31),delay=(14,29,6),verb=(14,2.05,23),chorus=12)
new('B002','Steel Horizon','Lead','Silver Relay','German hard trance saw/pulse lead, narrower, fast attack and short tail; one oscillator adds a fifth for single-note melodies.',dict(osc1Unison=5,osc1Range=24,osc1Detune=.32,osc1Width=.54,osc1Rand=.33,osc1Gain=-3,osc2Wave=2,osc2Semitone=7,osc2Gain=-13,cutoff=5100,filterMode=4,filterInputDrive=.26,res=.19,ampSustain=.74,release=.095,voiceMode=2,glideTime=.025),delay=(10,22,5),verb=(9,1.35,19),chorus=8)
new('B003','Afterburner Signal','Lead','Silver Relay','Acid-adjacent sync-flavoured pulse lead with a saw centre, fast envelope and resonant attack.',dict(wave=1,osc1Unison=3,osc1Width=.36,osc1Range=17,osc1Warp=3,osc1WarpAmount=.24,osc2Wave=1,osc2Gain=-8,osc1Gain=-4,cutoff=1800,res=.24,filterMode=4,filterEnvAmount=2.05,filterDecay=.18,filterSustain=.30,filterInputDrive=.23,voiceMode=2,glideTime=.042,ampSustain=.74,release=.11),delay=(13,24,6),verb=(10,1.7,18),chorus=7)
new('B004','Euphoric Skyline','Lead','Silver Relay','Bright uplifting chord lead: seven detuned saws and restrained octave shimmer, stereo centre retained.',dict(osc1Unison=7,osc1Range=39,osc1Detune=.45,osc1Width=.71,osc1Rand=.55,osc1Gain=-6,osc2Wave=1,osc2Octave=1,osc2Unison=3,osc2Range=19,osc2Width=.42,osc2Gain=-14,cutoff=9600,res=.09,filterEnvAmount=.38,filterInputDrive=.09,ampSustain=.90,release=.23,attack=.012,lowWeight=.04),delay=(17,32,6),verb=(19,2.9,31),chorus=14)
# Bass: note register, sub and transient tuned for offbeat/rolling MIDI.
new('B005','Kick Pocket','Bass','Backroom Pressure','Clear offbeat bass with a single saw and sine sub; dry mono, short tail, designed for notes around MIDI 43–48.',dict(osc1Octave=-1,osc1Gain=-5,osc2Enabled=0,osc2Unison=1,subEnabled=1,subOctave=-1,subLevel=.12,cutoff=630,filterMode=4,res=.14,filterEnvAmount=1.8,filterDecay=.12,filterSustain=.16,ampSustain=.64,ampDecay=.115,release=.055,voiceMode=1,filterInputDrive=.19,lowWeight=.18,ampVelocity=.3),macro2=('BODY','subLevel',.12))
new('B006','Rolling Voltage','Bass','Backroom Pressure','16th-note rolling bass: one saw plus a quieter pulse in the same octave, short filter decay and almost no release overlap.',dict(osc1Octave=-1,osc2Octave=-1,osc1Gain=-5,osc2Wave=2,osc2Gain=-12,cutoff=390,res=.13,filterMode=4,filterEnvAmount=2.2,filterDecay=.074,filterSustain=.12,attack=.003,ampDecay=.095,ampSustain=.38,release=.038,voiceMode=1,filterInputDrive=.22,lowWeight=.12),macro2=('BODY','lowWeight',.14))
new('B007','Reactor Reese','Bass','Backroom Pressure','Narrow Reese bass with opposing detune and a centred triangle layer, dry and mono-note for techno or hard trance.',dict(wave=0,osc1Octave=-1,osc1Unison=3,osc1Range=25,osc1Width=.24,osc1Detune=.55,osc1Rand=.25,osc1Gain=-5,osc2Wave=4,osc2Octave=-1,osc2Gain=-10,cutoff=720,res=.10,filterMode=4,filterEnvAmount=.67,filterDecay=.23,filterSustain=.55,ampSustain=.83,release=.095,voiceMode=1,filterInputDrive=.23,lowWeight=.16),macro2=('WEIGHT','lowWeight',.18))
new('B008','Warehouse Motor','Bass','Backroom Pressure','FM-coloured techno bass: sine core with controlled phase modulation, lowpass and short dry articulation.',dict(wave=2,osc1Octave=-1,osc2Wave=3,osc2Octave=0,osc1Warp=1,osc1WarpAmount=.21,osc1WarpEnvelope=2,osc1Gain=-4,osc2Gain=-19,cutoff=920,res=.22,filterMode=4,filterEnvAmount=1.35,filterDecay=.14,filterSustain=.21,ampSustain=.48,release=.065,voiceMode=1,filterInputDrive=.28,lowWeight=.14),macro2=('FM','osc1WarpAmount',.15))
# Acid: controlled resonant curves, accents on velocity and overlapping MIDI for glide.
new('B009','Corrosive Current','Acid','Violet Squelch','Dry acid saw with resonant filter, expressive velocity and medium slide. Use overlapping MIDI for legato.',dict(wave=31,osc2Enabled=0,osc1Octave=-1,osc1Gain=-5,filterMode=6,cutoff=410,res=.62,filterEnvAmount=2.55,filterDecay=.16,filterSustain=.07,filterVelocity=.85,filterInputDrive=.25,voiceMode=2,glideTime=.065,ampDecay=.23,ampSustain=.58,release=.055,lowWeight=.09),macro2=('BITE','res',.17))
new('B010','Black Diode','Acid','Violet Squelch','Square-wave acid with tighter 16th-note accent and higher resonant bite.',dict(wave=32,osc2Enabled=0,osc1Octave=-1,osc1Gain=-4,filterMode=6,cutoff=295,res=.69,filterEnvAmount=3.0,filterDecay=.095,filterSustain=.04,filterVelocity=1.08,filterInputDrive=.31,voiceMode=2,glideTime=.038,ampDecay=.13,ampSustain=.42,release=.045,lowWeight=.05),macro2=('ACCENT','filterVelocity',.12))
# Melodic plucks and punchy rave/techno stabs.
new('B011','Prism Pluck','Pluck','Crystalline Steps','Clean, bright trance pluck; compact saw/triangle voicing, dotted echo and short plate.',dict(wave=0,osc1Unison=3,osc1Range=16,osc1Width=.43,osc1Gain=-6,osc2Wave=4,osc2Gain=-12,cutoff=1100,res=.13,filterMode=4,filterEnvAmount=3.0,filterDecay=.15,filterSustain=.05,ampDecay=.21,ampSustain=0,release=.13,attack=.0035),delay=(21,32,6),verb=(12,1.6,17))
new('B012','Glass Tide','Pluck','Crystalline Steps','Mellow glassy digital pluck for uplifting breakdowns, triangle plus bell octave.',dict(wave=3,osc1Gain=-5,osc2Wave=21,osc2Octave=1,osc2Gain=-14,cutoff=2600,res=.11,filterEnvAmount=1.9,filterDecay=.22,filterSustain=.1,ampDecay=.31,ampSustain=.015,release=.20,attack=.006,lowWeight=.05),delay=(23,29,6),verb=(17,2.35,22))
new('B013','Foundry Hit','Stabs','Northline Chords','Warehouse square-wave stab: fast filter movement and a clipped dry core; play syncopated chord shapes.',dict(wave=1,osc1Gain=-6,osc2Wave=1,osc2Gain=-13,osc1Unison=1,cutoff=450,res=.23,filterMode=4,filterEnvAmount=3.2,filterDecay=.11,filterSustain=.03,ampDecay=.15,ampSustain=0,release=.075,filterInputDrive=.31),delay=(15,24,5),verb=(8,1.0,10))
new('B014','Parallel Sparks','Stabs','Northline Chords','Bright rave chord stab: saw with metallic FM edge, short envelope and echo; use minor or seventh chords.',dict(wave=0,osc1Unison=3,osc1Width=.40,osc1Range=17,osc1Gain=-7,osc2Wave=51,osc2Gain=-13,cutoff=2300,res=.14,filterEnvAmount=1.85,filterDecay=.11,filterSustain=.04,ampDecay=.19,ampSustain=.02,release=.09,filterInputDrive=.20),delay=(15,28,5),verb=(11,1.45,15))
new('B015','Dub Chamber','Stabs','Northline Chords','Dark chord stab with a slow-decaying lowpass sweep and rhythmic filtered echo.',dict(wave=0,osc1Unison=3,osc1Width=.36,osc1Gain=-7,osc2Wave=2,osc2Gain=-12,cutoff=480,res=.29,filterMode=4,filterEnvAmount=1.5,filterDecay=.19,filterSustain=.08,ampDecay=.23,ampSustain=.06,release=.105,filterInputDrive=.15),delay=(24,40,6),verb=(15,2.5,25))
# Pads: voice budgets and expressive timbres, not all supersaws.
new('B016','Polar Chorus','Pads','Ice Cathedral','Lush analog-style saw and pulse ensemble with restrained detune, smooth filter attack and large hall.',dict(osc1Unison=5,osc1Range=18,osc1Width=.61,osc1Rand=.34,osc1Gain=-8,osc2Wave=2,osc2Unison=3,osc2Range=11,osc2Width=.38,osc2Gain=-13,cutoff=2200,res=.11,filterEnvAmount=.8,filterAttack=.065,filterDecay=1.4,filterSustain=.58,ampDecay=1.9,ampSustain=.85,padEnvelopeRange=1,attack=.045,release=.145,filterRelease=.09,lowWeight=.06,analogueCharacter=.31),verb=(24,4.5,28),chorus=24,mod=('cutoff',.13,.028))
new('B017','Lunar Choir','Pads','Low Altitude Choir','Dark vowel choir, low triangle support and breathing filter; stereo space without heavy sub.',dict(wave=10,osc1Unison=3,osc1Range=13,osc1Width=.48,osc1Gain=-7,osc2Wave=4,osc2Octave=0,osc2Gain=-13,cutoff=1600,res=.16,filterEnvAmount=.60,filterAttack=.055,filterDecay=1.25,filterSustain=.63,ampDecay=2.3,ampSustain=.89,padEnvelopeRange=1,attack=.05,release=.167,filterRelease=.11,lowWeight=.07),verb=(26,4.7,32),chorus=20,mod=('cutoff',.09,.035))
new('B018','Nebula Strings','Pads','Ice Cathedral','Airy uplifting strings using saw and string-resonator tone, economical four-voice oscillator stack.',dict(wave=48,osc1Unison=3,osc1Range=24,osc1Width=.63,osc1Gain=-7,osc2Wave=1,osc2Gain=-13,cutoff=4700,res=.08,filterEnvAmount=.72,filterAttack=.04,filterDecay=1.2,filterSustain=.72,ampDecay=2,ampSustain=.91,padEnvelopeRange=1,attack=.035,release=.13,filterRelease=.10,noiseLevel=.008,lowWeight=.04),verb=(23,4.0,29),chorus=19,mod=('cutoff',.18,.023))

bank['presets']=rows
# Import recognizes the same factory ID and only overwrites unedited files matching the earlier manifest hashes.
bank['name']='Factory Batch - Research Edition'
def categories(rs):return dict(collections.Counter(x['category'] for x in rs))
assert len(rows)==119 and len({x['id'] for x in rows})==len(rows) and len({x['name'] for x in rows})==len(rows)
assert all(len(payload[x['file']])<512*1024*1024 for x in rows)
assert len({sh(payload[x['file']]) for x in rows})==len(rows)
for x in rows:
    b=payload[x['file']]; assert sh(b)==x['sha256'];r=unpack(b); p=params(r)
    assert len(p)==len(r.findall('PARAM')) and 80<=v(p,'cutoff')<=16000 and r.get('presetDisplayName')==x['name']
    assert all(math.isfinite(float(a.get('value'))) for a in p.values())
    fx=rack_read(r);assert fx.tag=='SpaceStack'; slots=fx.find('Chain');assert len({s.get('id') for s in slots})==len(slots)
    assert all(0<=int(s.get('id'))<16 for s in slots)
    assert all(math.isfinite(float(a.get('value'))) for a in fx.findall('PARAM'))
    if x['id'].startswith('B'):
        assert 1<=layer_count(r)<=10 and v(p,'osc1Enabled')==1
        assert v(p,'engineMode')==0 and v(p,'sampleOscEnabled')==0
        assert all(r.get('freeMacroTarget'+str(i)+'_0') in p for i in range(3))
    else:
        oldrow,oldbytes=original[x['name']]
        assert x['id']==oldrow['id']
        if x.get('previous_sha256'):assert x['previous_sha256']==sh(oldbytes)
        else:assert b==oldbytes
        # Existing waveform data, oscillator choices, original macro targets and sequences preserved.
        old=unpack(oldbytes);assert all(r.get(k)==w for k,w in old.attrib.items() if k!='spaceStackRack')
        op=params(old)
        assert all(v(op,k)==v(p,k) for k in op if k in p and (k in ('wave','osc2Wave','source') or k.startswith(('tranceArp','stepPitch','stepVelocity','stepOn'))))
        # Existing active oscillator count never increases.
        assert layer_count(r)<=layer_count(old)

oldsum=sum(a['old_osc_voices'] for a in audit if a['status']!='new original');newsum=sum(a['new_osc_voices'] for a in audit if a['status']!='new original')
summary={'prior_presets':101,'adjusted_presets':len(changed),'unchanged_presets':101-len(changed),'new_originals':18,'total':len(rows),'categories':categories(rows),'original_bank_active_oscillator_instances_sum_before':oldsum,'original_bank_active_oscillator_instances_sum_after':newsum,'static_validation':'PASS: binary header/size/XML/manifest SHA256, uniqueness, finite parameters, cutoff range, rack XML and slot IDs, backup hash, preserved wave/pattern metadata and no increased original oscillator counts','runtime_validation':'NOT RUN: Windows VST3 / FL Studio, audio rendering, peak/mono/CPU real-time measurements. Voice count is a proxy, not measured CPU. New content is original parameter programming; sound quality is not listener-certified.'}
csvfile=io.StringIO();writer=csv.DictWriter(csvfile,fieldnames=list(audit[0]));writer.writeheader();writer.writerows(audit)
OUT.with_suffix('.audit.csv').write_text(csvfile.getvalue());OUT.with_suffix('.validation.json').write_text(json.dumps(summary,indent=2))
with zipfile.ZipFile(OUT,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    z.writestr('Bank.json',json.dumps(bank,indent=2))
    for path,data in payload.items():z.writestr(path,data)
    z.writestr('Documentation/Preset-Audit.csv',csvfile.getvalue())
    z.writestr('Documentation/Validation.json',json.dumps(summary,indent=2))
print(json.dumps(summary,indent=2))
