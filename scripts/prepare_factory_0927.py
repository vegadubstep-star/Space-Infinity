#!/usr/bin/env python3
"""Three sequential, reviewable original voicing passes. No randomisation.
All historic factory IDs, assets and migration hashes persist. Native QA is separate.
"""
import json, math, pathlib, shutil, sys, tempfile, zipfile, zlib
from revoice_factory_0924 import parse,binary,sha,decode,encode
from revoice_factory_0925 import recipes
from prepare_factory_0926 import verified
from subprocess import run
HERE=pathlib.Path(__file__).resolve().parent
R=recipes()
H=json.loads((HERE/'factory_reference_0925_metrics.json').read_text())['presets']
PAD={'pad','air','choir','drone'}
BASS={'bass','reese','subbass','fmbass'}
LEAD={'hard','anthem','makina','morph'}
SHORT={'pluck','fmpluck','morphpluck','stab','morphstab','arp'}
FM={'fmpluck','fmbass'}
def clip(x,lo,hi):return max(lo,min(hi,x))
def reserve(d,m,density):
    a=(1-m)*10**(d['osc1Gain']/20)*(1+.65*density*m)
    b=m*10**(d['osc2Gain']/20)*(1+.65*density*(1-m))
    return math.sqrt(a*a+b*b+(.85*d['subLevel'])**2)
def stage(data,recipe,h,number):
    root=parse(data)
    nodes={x.get('id'):x for x in root.findall('PARAM')}
    old={k:float(v.get('value')) for k,v in nodes.items()}
    d=old.copy()
    f=recipe['family'];pad=f in PAD;bass=f in BASS;lead=f in LEAD;short=f in SHORT;acid=f=='acid';fm=f in FM
    detail=[]
    def put(k,v,lo=None,hi=None):
        if k not in nodes:raise KeyError(k)
        if lo is not None:v=clip(v,lo,hi)
        if not math.isfinite(v):raise ValueError((k,v))
        d[k]=v;nodes[k].set('value',format(v,'.9g'))
    def change(k,delta,lo,hi):put(k,d[k]+delta,lo,hi)
    if number==1:
        # A complementary lower-spectrum layer must remain audible without piling
        # on sub or making the already high-register patch artificially dark.
        before=reserve(d,d['mix'],d['bodyDensity'])
        octave=recipe['octave_b'];wave=recipe['wave_b']
        if pad:
            # High historical chord processing load: prefer fewer expensive
            # detuned taps only when a multi-tap anchor remains. Do not increase taps.
            a,b=int(d['osc1Unison']),int(d['osc2Unison'])
            if h['dry_cpu_pct']>100 and a+b>=6 and max(a,b)>=5:
                k='osc2Unison' if b>=a else 'osc1Unison'
                put(k,d[k]-2,1,16);detail.append('Reduced the larger unison ensemble by two taps; retained the other centre and stereo geometry.')
            elif h['dry_cpu_pct']>145 and a==3 and b==3:
                put('osc1Unison',1,1,16);put('osc1Width',0,0,1);detail.append('High-load historical chord render: use a firm single A anchor and triple B ensemble.')
            if f=='air':
                # Keep the airy family genuinely light; don't fill the sub band.
                change('osc2Gain',.25 if octave>=0 else -.25,-60,6)
                change('bodyDensity',-.025,0,1)
            elif f=='drone':
                change('osc1Gain',.4 if recipe['octave_a']<0 else .65,-60,6)
                change('osc2Gain',.35 if octave==0 else -.2,-60,6)
            elif f=='choir':
                change('osc2Gain',.45 if octave<=0 else .15,-60,6)
                change('osc2Blend',-.04,0,1)
            else:
                change('osc2Gain',.35+.5*recipe['mix'] if octave<=0 else -.15,-60,6)
                change('osc1Blend',-.035,0,1)
            detail.append('Pad architecture retains its wave pair, contrasting layer register and intentional low-band space.')
        elif lead:
            if octave<=0 and not fm:
                # Body layer differs with actual oscillator wave and recipe mix.
                amount=.35+.8*(1-recipe['mix']) if wave in (2,3,6,13,14,15,16,37,38,39,48) else .30+.45*recipe['mix']
                change('osc2Gain',amount,-60,6);change('osc1Blend',-.045,0,1)
                if f in {'hard','anthem','morph'}:change('bodyDensity',.035,0,1)
            else:
                change('osc1Gain',.55+.25*(1-recipe['mix']),-60,6)
                change('osc2Gain',-.25,-60,6)
            if f=='makina':change('osc2Blend',-.045,0,1)
            detail.append('Keep the primary fundamental clear; strengthen a complementary body layer, or restrain an upper-octave layer.')
        elif bass:
            if f=='subbass':
                change('osc2Gain',-.45,-60,6);change('subLevel',.015,0,1)
            elif f=='reese':
                change('osc1Blend',-.07,0,1);change('osc2Gain',.4,-60,6)
            elif fm:
                change('osc1WarpEnvDepth',-.035,0,1);change('osc1Gain',.25,-60,6)
            else:
                change('osc2Gain',.35 if octave<=0 else -.25,-60,6)
                change('subLevel',.008 if recipe['octave_a']>=0 else -.008,0,1)
            put('subPan',0,-1,1)
            detail.append('Protected centred sub, distinct midrange role; no additional unison or heavy EQ.')
        elif acid:
            change('osc1Gain',.25,-60,6);change('osc2Gain',-.15,-60,6)
            change('filterInputDrive',.014 if recipe['cutoff']<1400 else -.012,0,1)
            detail.append('Maintain resonant pitch articulation with small source/drive adjustments.')
        elif short:
            change('osc2Gain',.28+.28*recipe['mix'] if octave==0 and not fm else -.15,-60,6)
            change('osc1Gain',.20 if fm or octave>0 else .10,-60,6)
            if fm:change('osc1WarpEnvDepth',-.025,0,1)
            detail.append('Retain the authored short transient and harmonics, with modest oscillator gain balancing.')
        # Voltage proxy is only preventive headroom, never an audio measurement.
        after=reserve(d,d['mix'],d['bodyDensity'])
        put('presetReferenceGain',d['presetReferenceGain']-max(0,20*math.log10(max(after,1e-8)/max(before,1e-8))),-48,24)
    elif number==2:
        # Individual time constants based on existing physical recipe, not note-name hashes.
        attack=recipe['attack']*.001;release=recipe['release']*.001
        if pad:
            # Make pad LFO periods and rise time meaningfully different with the actual
            # envelope duration, wave content and layer-mix role.
            wave=int(recipe['wave_a']);r1=clip(1/(4.5+release*1.65+attack*.8),.035,.18)
            if f=='drone':r1*=.70
            if f=='air':r1*=1.13
            if wave in (7,19,20,21,50):r1*=.78
            rates=(r1,r1*.59,r1*.37)
            for i,rate in enumerate(rates,1):
                put(f'designerLfo{i}Speed',rate,.01,20)
                put(f'designerLfo{i}Rise',clip(attack*(.55+.33*i),.2,4),0,8)
            put('osc2LayerAttack',d['osc2LayerAttack']*(1.10 if f in ('air','choir') else .92 if f=='drone' else 1.04),.0015,8)
            put('osc2LayerSustain',d['osc2LayerSustain']+(.025 if f=='drone' else -.025 if f=='air' else .012),0,1)
            # Blend evolution should never pull the centre out from under a chord.
            if root.get('lfoFlexTarget0_0')=='mix':
                put('lfoFlexDepth0_0',min(d['lfoFlexDepth0_0'],.043+.06*recipe['mix']),-1,1)
            detail.append('Independent non-synchronous LFO periods tied to the authored attack/release, staggered rise, tuned B-layer emergence.')
        elif bass or acid:
            # Offbeat/rolling note articulation: 160 BPM sixteenth=93.75ms.
            limit=.082 if f=='subbass' or acid else .12
            put('osc2LayerRelease',min(d['osc2LayerRelease'],limit),.003,12)
            put('osc2LayerDecay',d['osc2LayerDecay']*(.90 if release<.09 else .95),.0015,8)
            change('filterVelocity',.025 if acid else .015,0,1)
            detail.append('Tight layer decay and release for dense rhythms; preserve the common sub envelope.')
        elif lead:
            if f=='makina':
                put('osc2LayerAttack',min(d['osc2LayerAttack'],.012),.0015,8)
                put('osc2LayerRelease',min(d['osc2LayerRelease'],.095),.003,12)
            elif f=='anthem':
                put('osc2LayerAttack',d['osc2LayerAttack']*(1.12 if recipe['octave_b']==0 else .90),.0015,8)
                change('osc2LayerSustain',.018 if recipe['octave_b']<=0 else -.02,0,1)
            else:
                put('osc2LayerDecay',d['osc2LayerDecay']*(.94 if recipe['octave_b']>0 else 1.035),.0015,8)
                change('filterVelocity',.025 if f=='hard' else .015,0,1)
            detail.append('Adjust complementary articulation to the intended melody speed and octave relation.')
        elif short:
            put('osc2LayerAttack',d['osc2LayerAttack']*(.88 if recipe['octave_b']>0 else 1.06),.0015,8)
            put('osc2LayerDecay',d['osc2LayerDecay']*(.96 if recipe['octave_b']>0 or fm else 1.05),.0015,8)
            # Preserve and extend existing macro target only if it is already mapped.
            if root.get('macroLabel0')=='TO LEAD':
                for j in range(16):
                    if root.get(f'freeMacroTarget0_{j}')=='osc2LayerSustain':
                        put(f'freeMacroDepth0_{j}',min(1-d['osc2LayerSustain'],.82),-1,1)
                        break
            detail.append('Improve short-layer articulation and maintain the actual pluck-to-lead transformation.')
    elif number==3:
        rack=parse(zlib.decompress(decode(root.get('spaceStackRack'))));rp={x.get('id'):x for x in rack.findall('PARAM')}
        def fx(k,value,lo,hi):
            assert k in rp and 'SS_'+k in nodes,k
            value=clip(value,lo,hi);rp[k].set('value',format(value,'.9g'));put('SS_'+k,value,lo,hi)
        def get(k):return float(rp[k].get('value'))
        for slot in rack.find('Chain'):
            i=int(slot.get('id'))+1;t=int(slot.get('type'));p=f'S{i}_fx{t}p'
            if t==9:
                # Tune the actual wet-path controls; no fake or legacy FX state.
                fast=f in {'makina','hard','stab','morphstab','arp','acid'}
                wet_cut=(220 if pad else 230 if fast else 190)+min(45,recipe['cutoff']*.005)
                fx(p+'18',wet_cut,20,20000)
                fx(p+'19',min(get(p+'19'),7900 if pad else 6800 if fast else 7400),20,20000)
                fx(p+'6',get(p+'6')+(-2 if fast else 1.5 if pad and recipe['release']>3500 else 0),0,94)
                fx(p+'24',get(p+'24')+(4 if fast else 2 if lead or short else 0),0,100)
                fx(p+'25',clip(get(p+'25')+5 if pad else get(p+'25'),0,65),0,100)
                detail.append('Delay wet high/low cuts, feedback and ducking based on the patch role and physical cutoff.')
            elif t==10:
                space=recipe['release']*.001
                fx(p+'3',get(p+'3')+(8 if lead or short else 3 if f=='air' else 0),0,300)
                fx(p+'6',get(p+'6')+(3 if pad else 1),0,100)
                fx(p+'7',get(p+'7')*(1.08 if f=='air' else .94 if f in ('drone','choir') else .98),20,20000)
                fx(p+'8',get(p+'8')+(3 if pad and not f=='drone' else 0),0,100)
                fx(p+'20',max(get(p+'20'),235+min(65,recipe['cutoff']*.006)),20,20000)
                fx(p+'25',get(p+'25')+(5 if lead or short else 1),0,100)
                if f in {'makina','stab','morphstab','arp','acid'}:
                    fx(p+'4',min(get(p+'4'),1.5+min(space,.30)),.15,15)
                detail.append('Reverb predelay, diffusion, damping and wet-cut refinement; faster patterns preserve articulation.')
        root.set('spaceStackRack',encode(zlib.compress(binary(rack),6)))
        # Historical render is only a prioritisation aid. A modest bounded trim prevents
        # loudness-only "improvement". Peak estimate must leave headroom.
        goals={'Lead':-22.0,'Pads':-21.0,'Bass':-24.5,'Acid':-25.0,'Pluck':-24.0,'Stabs':-25.0,'Arps & Sequences':-25.0}
        error=goals[h['category']]-h['dry_lufs']
        trim=clip(.28*error,-1.8,1.8) if abs(error)>3 else 0
        if trim>0:trim=min(trim,max(0,20*math.log10(.58/max(.01,h['wet_dry_true_peak']))))
        put('presetReferenceGain',d['presetReferenceGain']+trim,-48,24)
        detail.append('Historical 0.9.25 outlier trim only; bounded to ±1.8 dB, subject to new native safety and body tests.')
    else:raise ValueError(number)
    root.set('factoryDescription',f'0.9.27 pass {number}: '+recipe['brief']+'; native and subjective approval remain separate.')
    result=binary(root)
    assert parse(result).get('presetKey')==root.get('presetKey')
    changes={k:[old[k],v] for k,v in d.items() if abs(old[k]-v)>1e-7}
    return result,{'role':recipe['brief'],'family':f,'historical_metrics':h,'pass':number,'why':detail,'changed_parameters':changes}
def canonical_write(z,name,data):
    i=zipfile.ZipInfo(name,date_time=(2026,12,18,0,0,0));i.compress_type=zipfile.ZIP_DEFLATED
    i.external_attr=0o100644<<16
    z.writestr(i,data,compress_type=zipfile.ZIP_DEFLATED,compresslevel=6)
def develop(src,dst,number):
    version='0.9.26' if number==1 else '0.9.27'
    m=verified(src,version);rows=[];assert set(R)==set(H)=={x['name'] for x in m['presets']}
    with zipfile.ZipFile(src) as z,zipfile.ZipFile(dst,'w') as out:
        files={x['file'] for x in m['presets']}
        for row in m['presets']:
            name=row['name'];old=z.read(row['file']);new,change=stage(old,R[name],H[name],number)
            hist=set(row.get('previous_sha256s',[]));hist.update(h for h in (row.get('previous_sha256'),) if h);hist.discard(row['sha256'])
            row.update(sha256=sha(new),previous_sha256=row['sha256'],previous_sha256s=sorted(hist))
            canonical_write(out,row['file'],new);rows.append(dict(name=name,**change))
        m.update(name=f'Factory 0.9.27 Pass {number}',minimum_version='0.9.27')
        canonical_write(out,'Bank.json',json.dumps(m,indent=2))
        for name in z.namelist():
            if name not in files and name!='Bank.json':canonical_write(out,name,z.read(name))
        canonical_write(out,f'Documentation/Refinement-Pass-{number}.json',json.dumps(rows,indent=2))
    verified(dst,'0.9.27')
    assert len(rows)==119
    print(f'Pass {number}: {len(rows)} state hashes verified; {sum(bool(x["changed_parameters"]) for x in rows)} parameter-refined patches')
def main():
    p=pathlib.Path(sys.argv[1]);qa=pathlib.Path(sys.argv[2]) if len(sys.argv)>2 else None
    with zipfile.ZipFile(p) as z:version=json.loads(z.read('Bank.json'))['minimum_version']
    if version=='0.9.27':
        verified(p,version)
        if qa:
            for n in (1,2):verified(qa/f'Factory-0927-Pass-{n}.zip','0.9.27')
        return
    with tempfile.TemporaryDirectory() as tmp:
        t=pathlib.Path(tmp);dest=qa or t;dest.mkdir(parents=True,exist_ok=True)
        orig=t/'original.zip';shutil.copyfile(p,orig)
        if version!='0.9.26':
            run([sys.executable,str(HERE/'prepare_factory_0926.py'),str(orig),str(dest)],check=True)
        elif qa and not (dest/'Factory-0925-Original.zip').exists():raise ValueError('Need 0.9.25 lineage before full QA')
        verified(orig,'0.9.26')
        if qa:shutil.copyfile(orig,dest/'Factory-0926-Original.zip')
        passes=[dest/f'Factory-0927-Pass-{i}.zip' for i in range(1,4)]
        for i,output in enumerate(passes,1):develop(orig if i==1 else passes[i-2],output,i)
        shutil.copyfile(passes[-1],p)
    verified(p,'0.9.27')
if __name__=='__main__':main()
