#!/usr/bin/env python3
"""Individual 0.9.25 design candidates. Physical units; original hashes and assets retained.
A recipe is explicitly authored per patch. Build B is a controlled alternative, not randomisation.
No candidate claims subjective approval. Native audit and human review are distinct.
"""
import argparse,collections,csv,hashlib,json,math,pathlib,shutil,zipfile,zlib
from revoice_factory_0924 import parse,binary,decode,encode,sha,clamp,main as previous
HERE=pathlib.Path(__file__).resolve().parent
BASE=json.loads((HERE/'factory_baseline_0924.json').read_text())
FIELDS='name family wave_a wave_b octave_a octave_b taps_a taps_b cents_a cents_b cutoff env attack decay sustain release warp_a amount_a warp_b amount_b mix brief'.split()
def recipes():
    with (HERE/'factory_design_0925.tsv').open() as f:
        out={r[0]:dict(zip(FIELDS,[*r[:2],*map(float,r[2:-1]),r[-1]])) for r in csv.reader(f,delimiter='|') if r and not r[0].startswith('#')}
    assert len(out)==119 and set(out)==set(BASE)
    return out
def inverse_detune(cents):
    # EnsembleUnison::ratio, range fixed in cents and amount nonlinear.
    # 0.72 a^2 + 0.28 a = desired cents / range.
    return (-.28+math.sqrt(.28*.28+4*.72*cents/48))/(2*.72)
def sine_curve(root,nodes,number,rate,phase,target,depth):
    prefix=f'designerLfo{number+1}'
    def setv(k,v): nodes[k].set('value',format(v,'.8g'))
    for k,v in {'Enabled':1,'Speed':rate,'Sync':0,'Mode':0,'CurveEnabled':1,'CurveCount':17,'Phase':phase,'Mono':0,'Smooth':70,'Rise':.5,'Host':0}.items():setv(prefix+k,v)
    for i in range(17):
        setv(prefix+'X'+str(i),i/16)
        setv(prefix+'Y'+str(i),.5-.5*math.cos(2*math.pi*i/16))
        setv(prefix+'Bend'+str(i),0)
    root.set(f'lfoFlexTarget{number}_0',target)
    setv(f'lfoFlexDepth{number}_0',depth);setv(f'lfoFlexPolarity{number}_0',1)
def state(old,r,alternative=False):
    q=parse(old);n={x.get('id'):x for x in q.findall('PARAM')}
    o={k:float(x.get('value')) for k,x in n.items()}
    def s(k,v):
        if k not in n:raise KeyError(k)
        if not math.isfinite(v):raise ValueError((k,v))
        n[k].set('value',format(v,'.8g'))
    def put(**kw):
        for k,v in kw.items():s(k,v)
    f=r['family'];p=f in ('pad','choir','drone','air');b=f in ('bass','subbass','reese','fmbass');a=f=='acid'
    short=f in ('pluck','fmpluck','morphpluck','arp','stab','morphstab','makina')
    anthem=f=='anthem';morph=f.startswith('morph');fm=f in ('fmpluck','fmbass')
    wavea,waveb=int(r['wave_a']),int(r['wave_b'])
    assert wavea!=30 or int(o['wave'])==30, r['name']
    # Actual physical layer coefficients = dB gain * linear layer mix.
    # Alternative: same register and envelope but a less dense complementary layer.
    ua,ub=int(r['taps_a']),int(r['taps_b']);ca,cb=r['cents_a'],r['cents_b']
    if alternative:
        if p or anthem:ub=max(1,ub-2);cb*=.68
        elif fm:waveb=2; r=dict(r,amount_a=r['amount_a']*.52)
        elif wavea!=30:waveb=3 if waveb!=3 else 6
        else:ub=1;waveb=6
    mix=r['mix'];gA=-5.0 if p else -4.0 if b or a else -5.5;gB=-8 if p or anthem else -9.5
    if wavea==2 and fm:gA=-4.5;gB=-17
    if alternative:gB-=1.25
    # Keep single-layer power comparable to old and reserve measured peak headroom.
    oldA=(1-o['mix'])*10**(o['osc1Gain']/20)*o['osc1Enabled'];oldB=o['mix']*10**(o['osc2Gain']/20)*o['osc2Enabled']
    newA=(1-mix)*10**(gA/20);newB=mix*10**(gB/20)
    level=20*math.log10(max(.06,math.hypot(oldA,oldB))/max(.06,math.hypot(newA,newB)))
    audit=BASE[r['name']]
    # Baseline measured dry/wet/chord peaks are conservative constraints, not predicted loudness.
    target=-22 if p or anthem or f=='hard' else -24 if short else -23
    correction=clamp((target-audit['lufs'])*.25,-3,3)
    reserve=min(0,20*math.log10(.69/max(.01,audit['peak'])))
    ref=clamp(o['presetReferenceGain']+clamp(level,-5,3)+correction+reserve-2.0,-12,18)
    scale=12 if p else 1
    # Explicit cents calibration applies only to the ensemble route; preserve CPU optimisations.
    put(wave=wavea,osc2Wave=waveb+1,osc1Enabled=1,osc2Enabled=1,osc1Octave=r['octave_a'],osc2Octave=r['octave_b'],
        osc1Semitone=0,osc2Semitone=0,osc1Tune=0 if short or a or b else -1.1,osc2Tune=0 if short or a or b else 1.7,
        osc1Gain=gA,osc2Gain=gB,mix=mix,modernUnison=1,manualUnison=1,ensembleUnison=1,
        osc1Unison=ua,osc2Unison=ub,osc1Range=48,osc2Range=48,osc1Detune=inverse_detune(ca),osc2Detune=inverse_detune(cb),
        osc1UnisonMode=1,osc2UnisonMode=2,osc1Blend=.54 if p or anthem else .44,osc2Blend=.82 if anthem else .72,
        osc1Stack=0,osc2Stack=0,osc1Width=(.47 if p else .34 if anthem else .18) if ua>1 else 0,
        osc2Width=(.80 if p else .82 if anthem else .46) if ub>1 else 0,osc1Pan=0,osc2Pan=0,
        osc1PhaseReset=0 if p or anthem else 1,osc2PhaseReset=0 if p or anthem else 1,
        osc1Rand=.27 if p else .2 if anthem else .035,osc2Rand=.39 if p else .32 if anthem else .045,
        osc1Warp=r['warp_a'],osc2Warp=r['warp_b'],osc1WarpAmount=r['amount_a'],osc2WarpAmount=r['amount_b'],
        osc1WarpSpread=0,osc2WarpSpread=0,osc1WTSpread=0,osc2WTSpread=0,
        osc1WarpEnvelope=2 if fm else 0,osc2WarpEnvelope=0,oscTransition=0,
        padEnvelopeRange=int(p),ampTimed=1,ampLong=0,ampHold=0,
        attack=r['attack']/1000/scale,ampDecay=r['decay']/1000,ampSustain=r['sustain'],release=r['release']/1000/scale,
        cutoff=r['cutoff'],filterEnvAmount=r['env'],filterAttack=(.32*r['attack']/1000 if p else .0015)/scale,
        filterDecay=clamp(r['decay']/1000*(.68 if short or a or b else .85),.035,5),
        filterSustain=.77 if p else .47 if anthem or f=='hard' or morph else .16 if b or a or f=='makina' else .09,
        filterRelease=r['release']/1000/scale*.72,filterHold=0,filterMode=6 if a else 4 if b or f in ('hard','drone','fmpluck') else 0,
        characterFilterMode=0,filterVelocity=.25 if p else .65 if a or b else .38,
        ampVelocity=.27 if p else .38,
        subEnabled=1,subWave=1 if f=='reese' else 0,subPan=0,routeSub=0,
        subOctave=-1,subLevel=.22 if f=='subbass' else .15 if b else .025 if a else .045 if f=='drone' else .012,
        lowWeight=.10 if b else .045 if p else .075,
        noiseLevel=.012 if f=='air' else .004 if p else 0,airPink=1,airHighPass=3000,
        filterInputDrive=.24 if a else .13 if b or f=='hard' or f=='makina' else .045 if p else .07,
        res=clamp(o['res'],.54,.74) if a else .15 if b else .10 if p or anthem else .16,
        drive=.045 if a else .025 if b else .012,soundLife=.14 if p else .07 if anthem else .025,
        presetReferenceGain=ref,outputSafety=1,declickEnabled=1,routeA=1,routeB=1,
        voiceMode=2 if a else 1 if b else 0 if p or anthem or short else o['voiceMode'],
        glideTime=clamp(o['glideTime'],.025,.12) if a else 0 if p or short or b else min(o['glideTime'],.045))
    if not morph and wavea!=30:s('wavetableScan',0)
    if p and f=='choir': # vowel waveforms, not asserted to be true formant processing
        s('filterVowel',1.2)
    if fm: # exact 1:2 or 1:1 phase source; oscillator B remains subtly audible.
        s('osc1Rand',0);s('osc2Rand',0);s('osc1Phase',0);s('osc2Phase',0)
    # Remove previous assignments only for LFO and three assignable controls;
    # legacy macro/velocity/root data remains unless explicitly replaced.
    for k in list(q.attrib):
        if k.startswith(('lfoFlexTarget','freeMacroTarget')):del q.attrib[k]
    for i in range(3):
        s(f'designerLfo{i+1}Enabled',0);s(f'freeMacro{i}',0)
        for j in range(16):
            s(f'lfoFlexDepth{i}_{j}',0);s(f'freeMacroDepth{i}_{j}',0)
    # Three independent actual LFO routes, not three identical beat clocks.
    if p:
        if wavea==30: target='wavetableScan'
        elif r['warp_a']!=0:target='osc1WarpAmount'
        elif r['warp_b']!=0:target='osc2WarpAmount'
        else:target='mix'
        hz=.065 if f=='drone' else .13 if f=='pad' else .083 if f=='choir' else .105
        sine_curve(q,n,0,hz,.13,target,.055 if target!='mix' else .065)
        sine_curve(q,n,1,.047 if f=='drone' else .091,.39,'cutoff',min(.022,r['cutoff']*.12/15920))
        sine_curve(q,n,2,.031 if f=='choir' else .071,.66,'osc2Gain',.017)
    elif morph:
        sine_curve(q,n,0,.18 if f=='morph' else .36,.1,'wavetableScan',.07)
    elif anthem:
        sine_curve(q,n,0,.12,.23,'mix',.025)
    # Preserve rack module identities and calibrate their real parameters.
    rack=parse(zlib.decompress(decode(q.get('spaceStackRack'))));rp={x.get('id'):x for x in rack.findall('PARAM')}
    def fx(k,v):
        if k not in rp:raise KeyError(k)
        rp[k].set('value',format(v,'.8g'));s('SS_'+k,v)
    def fg(k):return float(rp[k].get('value'))
    space=None; delay=None
    for slot in rack.find('Chain'):
        i=int(slot.get('id'))+1;t=int(slot.get('type'));pre=f'S{i}_fx{t}p'
        if t==9:
            delay='SS_'+pre+'11'
            # Independent sync: eighth and dotted eighth; faster hard trance/makina mostly short.
            fx(pre+'4',5 if p or anthem or f=='pluck' else 3);fx(pre+'5',6 if p or anthem or f=='pluck' else 5)
            fx(pre+'6',24 if p else 28 if anthem else 18 if short else 21)
            fx(pre+'11',17 if p else 14 if anthem else 10 if short else 9)
            fx(pre+'18',260 if p else 220);fx(pre+'19',7400 if p else 6400)
            fx(pre+'24',20 if p else 35)
        if t==10:
            space='SS_'+pre+'14'
            decay=clamp(r['release']/1000*1.25,2.8,6.4) if p else 2.9 if anthem else 1.45 if f in ('makina','stab','morphstab','arp') or a else 2.2
            fx(pre+'4',decay);fx(pre+'3',28 if anthem else 32 if p else 18)
            fx(pre+'6',84 if p else 75);fx(pre+'7',6500 if p else 5600)
            fx(pre+'8',22 if p else 13);fx(pre+'9',.17 if p else .25)
            fx(pre+'14',24 if p else 16 if anthem else 10 if short else 12)
            fx(pre+'20',280 if p else 250);fx(pre+'21',8600 if p else 6800)
            fx(pre+'25',15 if p else 30)
        if t==1 and p:
            pre=f'S{i}_';fx(pre+'rate',.19 if f=='pad' else .12);fx(pre+'mix',18 if f=='pad' else 13)
    q.set('spaceStackRack',encode(zlib.compress(binary(rack),6)))
    # Flexible modulation offsets are normalised to the destination range.
    # Macro 0 morphs envelope/brightness, 1 harmonic/width performance, 2 space/body.
    def macro(i,label,routes):
        q.set(f'macroLabel{i}',label)
        for j,(target,depth) in enumerate(routes):
            assert target in n and -1<=depth<=1,(target,depth)
            q.set(f'freeMacroTarget{i}_{j}',target);s(f'freeMacroDepth{i}_{j}',depth)
    fc=r['cutoff']
    if p:
        macro(0,'EVOLVE',[('mix',.20 if f!='choir' else -.18),('filterEnvAmount',.055),('osc2Gain',.032)])
        macro(1,'WARMTH',[('cutoff',-.027),('filterInputDrive',.075),('osc1Gain',.021)])
    elif short and f!='makina':
        macro(0,'TO LEAD',[('ampSustain',.68),('ampDecay',.06),('filterDecay',.055),('cutoff',min(.13,fc/15920*1.7)),('gain',-.080)])
        macro(1,'EDGE',[(('wavetableScan' if morph else 'osc1WarpAmount' if r['warp_a'] else 'filterInputDrive'),.11),('filterEnvAmount',.045)])
    elif b or a:
        macro(0,'TONE',[('cutoff',min(.10,fc/15920*2.4)),('filterEnvAmount',.055)])
        macro(1,'BITE',[('filterInputDrive',.11),('res',.07 if a else .04),('gain',-.04)])
    else:
        macro(0,'ENERGY',[('cutoff',min(.16,fc/15920*.9)),('filterEnvAmount',.04),('ampSustain',.10)])
        macro(1,'WIDTH' if ua>1 or ub>1 else 'EDGE',[('osc2Width',.14),('osc1Width',.09),('osc2Gain',.025)] if ua>1 or ub>1 else [('filterInputDrive',.09),('filterEnvAmount',.045)])
    if space or delay:
        routes=[(space,.12)] if space else []
        if delay:routes.append((delay,.07))
        routes.extend([('cutoff',-.012 if p else -.007),('gain',-.045)])
        macro(2,'SPACE',routes)
    else:
        macro(2,'BODY',[('subLevel',.065 if b else .035),('lowWeight',.085),('gain',-.04)])
    # A fourth, existing bipolar host macro (Shape), separate from 3 labelled UI macros.
    # Existing legacy route mapping indexes from macroTargets().
    put(macro3=0,macroRoute3=8,macroDepth3=.18,macroRoute3_1=15,macroDepth3_1=.13,macroRoute3_2=0,macroDepth3_2=0)
    q.set('factoryDescription','0.9.25 experimental design — '+r['brief']+'. A/B engine audit and listening approval required.')
    new=binary(q);assert parse(new).get('presetKey')==parse(old).get('presetKey')
    change={k:[o[k],float(x.get('value'))] for k,x in n.items() if abs(o[k]-float(x.get('value')))>1e-7}
    return new,change
def make(source,dest,alternative=False):
    recipes_by_name=recipes();changes=[]
    with zipfile.ZipFile(source) as z:
        m=json.loads(z.read('Bank.json'));assert m['minimum_version']=='0.9.24' and len(m['presets'])==119 and z.testzip() is None
        with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as out:
            for r in m['presets']:
                name=r['name'];old=z.read(r['file']);assert sha(old)==r['sha256']==BASE[name]['sha256'],(name,r['sha256'],BASE[name]['sha256'])
                new,change=state(old,recipes_by_name[name],alternative)
                assert len(change)>10
                history=set(r.get('previous_sha256s',[]));history.update(h for h in (r.get('previous_sha256'),) if h);history.discard(r['sha256'])
                r.update(sha256=sha(new),previous_sha256=r['sha256'],previous_sha256s=sorted(history))
                out.writestr(r['file'],new)
                changes.append({'name':name,'category':r['category'],'recipe':recipes_by_name[name],'baseline':BASE[name],'changed_parameters':change})
            m.update(name='Factory 0.9.25 '+('Alternative B' if alternative else 'Individual Design A'),minimum_version='0.9.25')
            out.writestr('Bank.json',json.dumps(m,indent=2))
            for name in z.namelist():
                if name.startswith('Audition-MIDI/'):out.writestr(name,z.read(name))
            out.writestr('Documentation/Design-Change-Log.json',json.dumps(changes,indent=2))
            out.writestr('Documentation/Read-Me.txt','119 explicit original recipes, baseline migration hashes; candidate '+('B' if alternative else 'A')+'. Native and subjective approval are separate.')
    with zipfile.ZipFile(dest) as z:
        assert z.testzip() is None and len({r["id"] for r in m['presets']})==119 and all(sha(z.read(r['file']))==r['sha256'] for r in m['presets'])
    print('119 verified states: '+str(dest))
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('source',type=pathlib.Path);p.add_argument('destination',type=pathlib.Path);p.add_argument('--alternative',action='store_true');args=p.parse_args()
    make(args.source,args.destination,args.alternative)
