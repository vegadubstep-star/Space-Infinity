#!/usr/bin/env python3
"""Replace the 119 installed 0.9.25 candidates one for one, with extension-aware voicings.
Original A bank and alternate extension design remain QA-only. No personal preset path is accessed.
"""
import json,math,pathlib,shutil,sys,tempfile,zipfile,xml.etree.ElementTree as ET
from revoice_factory_0924 import parse,binary,sha
from revoice_factory_0925 import recipes
from subprocess import run
F=recipes()
def clamp(v,a,b):return max(a,min(b,v))
def verified(path,version):
    with zipfile.ZipFile(path) as z:
        m=json.loads(z.read('Bank.json'))
        assert m['minimum_version']==version and len(m['presets'])==len({r['id'] for r in m['presets']})==119 and z.testzip() is None
        assert all(sha(z.read(r['file']))==r['sha256'] for r in m['presets'])
    return m
def develop(old,r,alternate):
    root=parse(old);n={x.get('id'):x for x in root.findall('PARAM')}
    before={k:float(x.get('value')) for k,x in n.items()}
    def put(k,v):
        assert math.isfinite(v),(k,v)
        if k not in n:n[k]=ET.SubElement(root,'PARAM',id=k)
        n[k].set('value',format(v,'.9g'))
    def vals(**kw):
        for k,v in kw.items():put(k,v)
    f=r['family'];name=r['name'];pad=f in ('pad','air','choir','drone');bass=f in ('bass','reese','subbass','fmbass','acid')
    lead=f in ('anthem','hard','makina','morph');short=not pad and not bass and not lead
    a=r['attack']*.001;d=r['decay']*.001;s=r['sustain'];rel=r['release']*.001
    fc=r['cutoff'];b_oct=r['octave_b'];b_taps=r['taps_b'];warpA=int(r['warp_a']);warpB=int(r['warp_b'])
    # Main voice remains the harmonic anchor. Independent oscillator B provides an
    # asymmetric attack/decay or a slowly emerging halo, never the only bass.
    track=clamp(.22+fc/16000*.24,.22,.46) if lead or short else .12 if bass else .35 if f=='air' else .20 if f=='drone' else .28
    mode=0;cut2=180;res2=0
    if pad:
        mode=1;cut2=clamp((83 if f=='air' else 31 if f=='drone' else 40)+fc*(.009 if f=='air' else .004),35,118)
        ab=clamp(a*(1.45 if f=='choir' else 1.75 if f=='air' else 1.28 if f=='drone' else 1.55),.22,4.2)
        db=clamp(d*(1.2 if f=='drone' else .9),.6,7)
        sb=.76 if f=='choir' else .83 if f=='air' else .9 if f=='drone' else .81
        rb=clamp(rel*(.89 if f=='drone' else .73 if f=='air' else .82),.45,9)
        driftA=1.15 if f=='choir' else 1.45 if f=='drone' else .8
        driftB=1.8 if f=='air' else 2.2 if f=='choir' else 1.55
    elif bass:
        # Tight spectral transient; the protected sub and common envelope do
        # not pass through the B-only envelope or this optional secondary HPF.
        track=.10 if f=='acid' else .12
        if f in ('subbass','reese'):mode=1;cut2=43 if f=='subbass' else 51
        ab=clamp(a*1.15,.002,.012);db=clamp(d*.64,.024,.14);sb=.72 if f=='reese' else .55 if f=='fmbass' else .62
        rb=clamp(rel*.85,.012,.10);driftA=0;driftB=.15 if f=='reese' else 0
    elif short or f=='makina':
        ab=clamp(a*(.70 if b_oct>0 else 1.45),.002,.025);db=clamp(d*(.57 if b_oct>0 else .8),.035,.24)
        sb=clamp(.12+s*.48,.12,.52);rb=clamp(rel*.76,.015,.18);driftA=0;driftB=.25 if b_taps>1 else 0
        if b_oct>0 and fc>4500:mode=2;cut2=clamp(fc*2.3,7500,14000)
    else:
        ab=clamp(a*(2.4 if f=='anthem' else 1.6),.006,.06);db=clamp(d*(1.02 if b_oct<=0 else .62),.08,.72)
        sb=.94 if f=='anthem' and b_oct==0 else .74 if b_oct>0 else .86;rb=clamp(rel*.88,.035,.35)
        driftA=.55 if f=='anthem' else .3;driftB=1.15 if f=='anthem' else .5
        if f=='anthem':mode=1;cut2=clamp(40+fc*.008,50,83)
    # B alternative has a more immediate, steady harmonic core; controlled
    # comparison rather than a second randomised bank.
    if alternate:ab=max(.002,ab*.58);sb=min(1,sb+.13);driftB*=.55;mode=0;track*=.65
    vals(filterKeyTrack=track,filter2Mode=mode,filter2Cutoff=cut2,filter2Res=res2,
         osc1LayerEnv=0,osc1LayerAttack=.015,osc1LayerDecay=.3,osc1LayerSustain=1,osc1LayerRelease=.2,
         osc1WarpLayer=0,osc1DriftCents=driftA,osc1WarpEnvDepth=1,
         osc2LayerEnv=1,osc2LayerAttack=ab,osc2LayerDecay=db,osc2LayerSustain=sb,osc2LayerRelease=rb,
         osc2WarpLayer=int(warpB!=0 and not bass and not alternate),osc2DriftCents=driftB,osc2WarpEnvDepth=.38 if pad else .65,
         freeMacro3=0)
    # Body redevelopment: upstream oscillator voltage first, then compensate
    # the approximate level before the final VCA/limiter. Preserve the FM source
    # and deliberately airy architecture. No universal bass EQ or extra unison.
    densities={'hard':.76,'anthem':.80,'makina':.58,'morph':.67,'pad':.65,'drone':.64,
        'choir':.54,'air':.22,'bass':.60,'subbass':.42,'reese':.55,'fmbass':.22,
        'acid':.25,'pluck':.61,'fmpluck':.22,'morphpluck':.58,'stab':.61,'morphstab':.63,'arp':.54}
    density=densities[f]
    if b_oct>0:density*=.84
    if b_oct<0:density*=.90
    if alternate:density*=.48
    # B was typically almost 10 dB below A after linear mix. Preserve the
    # main oscillator's role but bring useful same-octave components forward.
    fm=f in ('fmpluck','fmbass')
    a_db=before['osc1Gain']+(1.4 if f=='acid' or fm else 1.6 if f=='air' else 2.3 if bass or pad else 2.6)
    b_db=before['osc2Gain']+(0 if fm else .9 if b_oct>0 else 2.15 if b_oct<0 or f=='air' or f=='acid' else 3.1)
    if alternate:a_db-=.55;b_db-=.85
    a_db=min(0,a_db);b_db=min(-1,b_db)
    # Existing lowWeight circuit is a protected octave foundation and a
    # 130 Hz centre shelf. Its earlier 4–10% use was barely audible.
    subs={'hard':.071,'anthem':.060,'makina':.046,'morph':.056,'pad':.046,
          'drone':.083,'choir':.036,'air':.012,'bass':.238,'subbass':.29,
          'reese':.225,'fmbass':.19,'acid':.040,'pluck':.045,'fmpluck':.017,
          'morphpluck':.041,'stab':.048,'morphstab':.052,'arp':.037}
    weights={'hard':.25,'anthem':.23,'makina':.17,'morph':.20,'pad':.205,'drone':.24,
             'choir':.16,'air':.055,'bass':.19,'subbass':.16,'reese':.21,
             'fmbass':.14,'acid':.098,'pluck':.16,'fmpluck':.055,
             'morphpluck':.15,'stab':.16,'morphstab':.18,'arp':.13}
    sub=subs[f];weight=weights[f]
    # Lower-octave oscillator already provides body; do not pile on rumble.
    if not bass and (b_oct<0 or r['octave_a']<0):sub*=.67;weight*=.85
    # Preserve the particularly delicate upper layer of air and FM presets.
    if f=='air' or fm:weight=min(weight,.14)
    if alternate:
        sub=before['subLevel']+(sub-before['subLevel'])*.55
        weight=before['lowWeight']+(weight-before['lowWeight'])*.55
    m=before['mix']
    old_a=(1-m)*10**(before['osc1Gain']/20)
    old_b=m*10**(before['osc2Gain']/20)
    new_a=(1-m)*10**(a_db/20)*(1+.65*density*m)
    new_b=m*10**(b_db/20)*(1+.65*density*(1-m))
    # Approximate independent oscillator RMS with a conservative sub term.
    # This is a prediction for headroom only, never a claimed measurement.
    def nominal(a,b,sub,weight):
        carrier=min(1,a+b)
        return math.sqrt(a*a+b*b+(sub*(1.12-.34*carrier))**2+(.27*weight*carrier*(1-min(1,2*sub)))**2)
    reserve=20*math.log10(max(1e-9,nominal(new_a,new_b,sub,weight))/max(1e-9,nominal(old_a,old_b,before['subLevel'],before['lowWeight'])))
    # Keep the output in its previous ballpark; final peak/LUFS is rendered.
    trim=clamp(before['presetReferenceGain']-max(0,reserve)-(.30 if pad or bass else .15),-48,24)
    vals(bodyDensity=density,osc1Gain=a_db,osc2Gain=b_db,subLevel=sub,lowWeight=weight,presetReferenceGain=trim)
    # Avoid double envelope in the original FM carrier; existing filter
    # envelope keeps the transient. Give its depth a controllable floor.
    if warpA and before.get('osc1WarpEnvelope',0)>0:put('osc1WarpEnvDepth',.8 if bass else .9)
    # Extend existing TO LEAD morph so B remains sustained as main amp opens.
    if root.get('macroLabel0')=='TO LEAD':
        for j,(target,depth) in enumerate([('osc2LayerSustain',min(.72,1-sb)),('osc2LayerDecay',.035)],5):
            root.set(f'freeMacroTarget0_{j}',target);put(f'freeMacroDepth0_{j}',depth)
    for j in range(16):put(f'freeMacroDepth3_{j}',0)
    # Purposeful fourth macro, target depths normalized by actual host ranges.
    if pad:
        label='HALO';routes=[('osc2LayerSustain',min(.18,1-sb)),('osc2LayerAttack',.055),('osc2DriftCents',.10),('osc2Gain',.025),('osc1Gain',-.010)]
        if mode==1:routes.append(('filter2Cutoff',-.0015))
    elif bass:
        label='PUNCH';routes=[('osc2LayerSustain',-.16),('osc2LayerDecay',-.005),('filterInputDrive',.045),('gain',-.025)]
    elif short or f=='makina':
        label='LAYER';routes=[('osc2LayerSustain',min(.31,1-sb)),('osc2LayerDecay',.012),('osc2Gain',.035),('osc1Gain',-.012)]
    else:
        label='BODY';routes=[('osc2LayerSustain',min(.20,1-sb)),('osc2Gain',.035),('filterKeyTrack',-.10),('gain',-.025)]
    if warpB and not bass:routes.append(('osc2WarpEnvDepth',-.15))
    if f not in ('air','fmpluck','fmbass','acid'):routes.append(('bodyDensity',min(.12,1-density)))
    root.set('macroLabel3',label)
    for j,(target,depth) in enumerate(routes):
        assert target in n and -1<=depth<=1
        root.set(f'freeMacroTarget3_{j}',target);put(f'freeMacroDepth3_{j}',depth)
    root.set('factoryDescription','0.9.26 extension candidate — '+r['brief']+'; '+label+' shapes the complementary layer. Listening approval outstanding.')
    data=binary(root)
    assert parse(data).get('presetKey')==parse(old).get('presetKey')
    change={k:[before.get(k),float(x.get('value'))] for k,x in n.items() if k not in before or abs(before[k]-float(x.get('value')))>1e-7}
    assert len(change)>=20 and all(parse(data).get(f'freeMacroTarget3_{j}')==target for j,(target,_) in enumerate(routes))
    return data,{'family':f,'role':r['brief'],'macro4':label,'macro4_routes':routes,'nominal_headroom_compensation_db':reserve,'changes':change}
def make(src,dest,alternate=False):
    m=verified(src,'0.9.25');changes=[]
    with zipfile.ZipFile(src) as z,zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as out:
        for row in m['presets']:
            old=z.read(row['file']);data,change=develop(old,F[row['name']],alternate)
            hist=set(row.get('previous_sha256s',[]));hist.update(h for h in (row.get('previous_sha256'),) if h);hist.discard(row['sha256'])
            row.update(sha256=sha(data),previous_sha256=row['sha256'],previous_sha256s=sorted(hist))
            out.writestr(row['file'],data);changes.append(dict(name=row['name'],**change))
        m.update(name='Factory 0.9.26 '+('Alternative B' if alternate else 'Development A'),minimum_version='0.9.26')
        out.writestr('Bank.json',json.dumps(m,indent=2))
        for name in z.namelist():
            if name.startswith('Audition-MIDI/'):out.writestr(name,z.read(name))
        out.writestr('Documentation/Design-Change-Log-0925.json',z.read('Documentation/Design-Change-Log.json'))
        out.writestr('Documentation/Extension-Change-Log-0926.json',json.dumps(changes,indent=2))
    verified(dest,'0.9.26')
def main():
    p=pathlib.Path(sys.argv[1]);qa=pathlib.Path(sys.argv[2]) if len(sys.argv)>2 else None
    with zipfile.ZipFile(p) as z:v=json.loads(z.read('Bank.json'))['minimum_version']
    if v=='0.9.26':
        verified(p,v)
        if qa is not None:verified(qa/'Factory-0925-Original.zip','0.9.25');verified(qa/'Factory-0926-Alternative.zip',v)
        return
    with tempfile.TemporaryDirectory() as directory:
        d=pathlib.Path(directory);orig=d/'original.zip';shutil.copyfile(p,orig)
        if v!='0.9.25':run([sys.executable,str(pathlib.Path(__file__).with_name('prepare_factory_0925.py')),str(orig)],check=True)
        verified(orig,'0.9.25')
        if qa is not None:
            qa.mkdir(parents=True,exist_ok=True);shutil.copyfile(orig,qa/'Factory-0925-Original.zip')
            make(orig,qa/'Factory-0926-Alternative.zip',True)
        dst=d/'new.zip';make(orig,dst);shutil.copyfile(dst,p)
    print('0.9.26: 119 updated factory identities verified')
if __name__=='__main__':main()
