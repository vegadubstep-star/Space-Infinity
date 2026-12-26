#!/usr/bin/env python3
"""Original hand-voiced 26-pad factory refresh for the exact FigBug-qualified DSP.
Only Pads are modified; old factory hashes allow safe automatic migration."""
import argparse, copy, hashlib, json, math, pathlib, sys, zipfile, zlib, xml.etree.ElementTree as ET
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parent.parent))
from revoice_factory_0924 import parse,binary,sha,decode,encode
from clean_recipes import R,FX,CHORUS,PHASER,WARM,SPECIAL

BASE='79d599c6abc0299d5202b409f4b80d8f14cbca1dba5848c2020dea8a745c5067'
def inverse(cents):return (-.28+math.sqrt(.28**2+4*.72*cents/48))/(2*.72)
def fmt(v):return format(float(v),'.9g')
def state(old,name,db_adjust=0):
    q=parse(old)
    p={x.get('id'):x for x in q.findall('PARAM')}
    assert len(p)==len(q.findall('PARAM'))
    orig={k:float(x.get('value')) for k,x in p.items()}
    def s(k,v):
        assert k in p,(name,k)
        assert math.isfinite(v),(name,k,v)
        p[k].set('value',fmt(v))
    def put(**kw):
        for k,v in kw.items():s(k,v)
    family,a,b,m,fl,fc,res,hp,at,de,su,rel,bat,bsu,m1,m2,m3,chain,brief=R[name]
    # Manual modern detuned stacks, two immutable bandlimited sources and separate layer envelopes.
    # The few PWM examples are deliberately low-tap, retain legacy warp only as needed.
    high=a[2]+b[2]>=12
    for i,layer in enumerate((a,b),1):
        w,octv,taps,cents,width,level=layer
        assert 1<=taps<=8 and 0<=cents<=48 and 0<=width<=1
        s('wave' if i==1 else 'osc2Wave',w+(i==2))
        for k,v in dict(Enabled=1,Octave=octv,Semitone=0,Tune=-.8 if i==1 else 1.35,
          Gain=level, Unison=taps,Range=48,Detune=cents/48.,Width=width,
          Pan=(-.11 if i==1 else .14) if name in ("First Light","Open Water","Wide Horizon","Nebula Strings") else ((-.045 if i==1 else .055) if taps>1 else 0),Blend=.75,UnisonMode=0,
          Stack=0,PhaseReset=0,Phase=.09 if i==1 else .61,Rand=1,
          Warp=0,WarpAmount=0,WTSpread=0,WarpSpread=0,WarpEnvelope=0,
          WarpLayer=0,WarpEnvDepth=0,DriftCents=.23 if i==1 else .44,
          LayerEnv=int(i==2),LayerAttack=.015 if i==1 else bat,LayerDecay=de*.75,
          LayerSustain=1 if i==1 else bsu,LayerRelease=.2 if i==1 else min(rel*.83,4.4)).items():s('osc'+str(i)+k,v)
    if name in ('Analog Stratus','Polar Chorus'):
        s('osc1Warp',3);s('osc1WarpAmount',.19 if name=='Analog Stratus' else .26)
    if name=='Polar Chorus':s('osc2Warp',3);s('osc2WarpAmount',.15)
    # Use subtle signature voice colour, not blanket gain or excessive low-mid reinforcement.
    sub=0.018 if family in ('Dark cinematic drone','Sacred low choir','Nocturnal analogue bed') else .006 if hp<110 else 0
    noise=.018 if name in ('Glacial Beam','Silicate Air','Nebula Strings') else .009 if name in ('Fracture Choir','Ice Cathedral','Soft Apparition','Lunar Choir') else .003
    ref=max(-7,min(7,orig['presetReferenceGain']-1.0))+db_adjust
    env=.45 if fl==3 else .8 if family in ('Flagship supersaw bloom','Euphoric supersaw','Open festival saw halo') else .36
    if name=='Far Meridian':env=.25
    put(source=0,sampleOscEnabled=0,engineMode=0,voiceMode=0,masterOctave=0,
        modernUnison=1,manualUnison=1,ensembleUnison=0,cleanVCO=1,softUnison=0,
        mix=m,oscTransition=0,wavetableScan=.24 if a[0]==30 else 0,osc2WTPos=0,
        detune=.005,padEnvelopeRange=1,ampTimed=1,ampLong=0,ampHold=0,
        attack=at/12,ampDecay=de,ampSustain=su,release=rel/12,
        ampAttackCurve=-.14 if at<.5 else .12,ampDecayCurve=.08,ampReleaseCurve=.35,
        ampVelocity=.24,cutoff=fc,res=res,filterMode=fl,characterFilterMode=0,
        filterEnvAmount=env,filterAttack=min(1,at*.63/12),filterDecay=min(8,de*.86),
        filterSustain=.76,filterRelease=rel*.72/12,filterHold=0,
        filterAttackCurve=.12,filterDecayCurve=.0,filterReleaseCurve=.38,
        filterVelocity=.19,filterKeyTrack=.30 if hp<150 else .16,
        filterInputDrive=.09 if fl==5 else .035,drive=.009,
        filter2Mode=1,filter2Cutoff=hp,filter2Res=0,filterVowel=0,filterMorph=0,
        routeA=1,routeB=1,routeSub=0,routeNoise=1,
        subEnabled=int(sub>0),subLevel=sub,subWave=0,subOctave=-1,subPan=0,
        noiseLevel=noise,airPink=1,airHighPass=3100 if hp<150 else 5200,noisePan=0,
        signatureVoicing=.22 if name=="Afterimage Vault" else .34 if high else .48 if fl==5 else .38,
        bodyDensity=.17 if name=="Afterimage Vault" else .24 if high else .30,lowWeight=.06 if hp<120 else .025,
        soundLife=.14,analogueOscDrift=.095,analogueVoiceSpread=.05,analogueFilterSpread=.022,
        analogueLabEnabled=0,oscMelt=.07 if high else .12 if fl==5 else .045,
        gain=.59,presetReferenceGain=ref,presetTrim=0,outputSafety=1,declickEnabled=1,
        stereoFilterUpgrade=1,glideTime=0,lfodepth=0,motionDepth=0,
        pitchEnvAmount=0,pitchBend=0,gateEnabled=0,pumpEnabled=0,patternMode=0,tranceArpEnabled=0,
        vibratoEnabled=0)

    q.set('circuitVoicingRevision','0')
    character,melt,sig,density,pre=WARM.get(name,(.06,0.,0.,0.,0.))
    put(analogueCharacter=character,analogueUpgrade=0,signatureVoicing=sig,bodyDensity=density,
        oscMelt=melt,filterInputDrive=pre,drive=0,lowWeight=0,soundLife=.035,
        analogueOscDrift=.035,analogueVoiceSpread=.012,analogueFilterSpread=.012,
        levelMatch=0,ampVelocity=.20,stereoFilterUpgrade=1)
    put(**SPECIAL.get(name,{}))
    # FX are only in the editable rack, never hidden duplicate wet paths.
    for k in ('compEnabled','delayEnabled','reverbEnabled','chorusEnabled','flangerEnabled','phaserEnabled','convolverEnabled','distEnabled','eqEnabled'):
        s(k,0)
    # Re-author independent LFOs. Use three different periods and phase offsets; local amounts stay modest.
    for k in list(q.attrib):
        if k.startswith(('lfoFlexTarget','freeMacroTarget','ampFlexTarget','filterFlexTarget')): del q.attrib[k]
    for i in range(3):
        pre=f'designerLfo{i+1}'
        for j in range(16):
            s(f'lfoFlexDepth{i}_{j}',0)
        target,hz,depth,phase=(m1,m2,m3)[i]
        assert target in p and .015<=hz<=.5
        cfg={'Enabled':1,'Speed':hz,'Sync':0,'Mode':0,'CurveEnabled':1,'CurveCount':17,
          'Phase':phase,'Mono':0,'Smooth':58+i*7,'Rise':.35+i*.18,'Delay':0,'Host':0,'Dotted':0,'Triplet':0}
        for k,v in cfg.items():s(pre+k,v)
        for j in range(17):
            ph=j/16
            # Sine, soft asymmetric wave, and gently evolving two-harmonic sine.
            v=(.5-.5*math.cos(2*math.pi*ph)) if i==0 else (.5-.42*math.cos(2*math.pi*ph)-.08*math.cos(4*math.pi*ph)) if i==1 else (.5-.43*math.cos(2*math.pi*ph)-.07*math.cos(6*math.pi*ph))
            s(pre+'X'+str(j),ph);s(pre+'Y'+str(j),v);s(pre+'Bend'+str(j),0)
        q.set(f'lfoFlexTarget{i}_0',target);s(f'lfoFlexDepth{i}_0',depth);s(f'lfoFlexPolarity{i}_0',1)
    # Build sparse native SpaceStack XML and matching top-level automation parameters from physical controls.
    rack=parse(zlib.decompress(decode(q.get('spaceStackRack'))))
    for x in list(rack):
        if x.tag in ('PARAM','Chain'):rack.remove(x)
    cc=ET.SubElement(rack,'Chain');rp={}
    def fx(key,v):
        s('SS_'+key,v)
        if key not in rp:rp[key]=ET.SubElement(rack,'PARAM',{'id':key,'value':fmt(v)})
        else:rp[key].set('value',fmt(v))
    def table(pre,values):
        for j,v in enumerate(values):fx(pre+str(j),v)
    fx('Input',0);fx('Output',0);fx('Wet',100);fx('Protect',0)
    rev,delay=FX[name];space=None;echo=None
    for j,letter in enumerate(chain):
        pre=f'S{j+1}_';typ={'C':1,'P':11,'G':14,'D':9,'R':10,'U':5}[letter]
        ET.SubElement(cc,'Slot',{'uid':f'orbital-pad-{name.lower().replace(" ","-")}-{j}','id':str(j),'type':str(typ)})
        if typ==1:
            rate,depth,delayms,tone,width,mix=CHORUS[name]
            for k,v in dict(bypass=0,level=0,mode=2,rate=rate,depth=depth,delay=delayms,tone=tone,width=width,mix=mix).items():fx(pre+k,v)
        elif typ==5:
            # Mild M/S widening while retaining a mono low end; no polarity inversion.
            table(pre+'fx5p',[0,0,0,0,20000,20,1,135,142,0,100])
        elif typ==11:
            rate,depth,centre,feedback,mix,stereo=PHASER[name]
            table(pre+'fx11p',[0,0,rate,depth,centre,feedback,mix,stereo,0,0])
        elif typ==9:
            ls,rs,fb,width,mix,hpfx,lpfx,diffuse,duck=delay
            # Sync fractions, ping-pong, independent filtered feedback and subtle ducking.
            table(pre+'fx9p',[0,0,250,375,ls,rs,fb,1,20,20000,width,mix,0,-2.5,-.5,-1.5,220,6500,hpfx,lpfx,0,0,0,diffuse,duck,38 if diffuse else 25])
            echo='SS_'+pre+'fx9p11'
        elif typ==10:
            style,prems,dec,diff,damp,mod,rate,width,mix,hpfx,lpfx=rev
            table(pre+'fx10p',[0,0,style,prems,dec,91 if style!=1 else 68,diff,damp,mod,rate,width,24 if style==0 else 16,20,20000,mix,-2.3,0,-1.0,220,5300,hpfx,lpfx,0,0,0,12])
            space='SS_'+pre+'fx10p14'
        else:
            # 64-point, 1-bar pattern with nonzero low floors and smoothing, not a hard cut.
            table(pre+'fx14p',[0,0,42,2,0,28,66,13,160,82])
            vals=[100,54,78,49,100,42,90,63,100,46,78,50,100,56,92,70]
            for i in range(64):
                step=vals[i//4];nxt=vals[(i//4+1)%16]
                fx(pre+'fx14p'+str(10+i),step+(nxt-step)*(i%4)/4)
    q.set('spaceStackRack',encode(zlib.compress(binary(rack),6)))
    # Four practical performance knobs: motion, tone, space, and slow layer lift.
    for i in range(4):
        s(f'freeMacro{i}',0)
        for j in range(16):s(f'freeMacroDepth{i}_{j}',0)
    def macro(i,label,routes):
        q.set(f'macroLabel{i}',label)
        for j,(target,amount) in enumerate(routes):
            assert target in p and abs(amount)<=1,(name,target)
            q.set(f'freeMacroTarget{i}_{j}',target);s(f'freeMacroDepth{i}_{j}',amount)
    macro(0,'MOVEMENT',[(m1[0],.10 if m1[0]!='cutoff' else .06),(m2[0],.06 if m2[0]!='cutoff' else .023)])
    macro(1,'COLOUR',[('cutoff',.08 if fc<3000 else .10),('filterInputDrive',.055),('oscMelt',.07),('gain',-.035)])
    route=([(space,.13)] if space else [])+([(echo,.10)] if echo else [])+[('gain',-.04)]
    macro(2,'SPACE',route)
    macro(3,'BLOOM',[('osc2Gain',.052),('osc2LayerSustain',.16),('osc2LayerAttack',.06),('gain',-.035)])
    # Preserve stable name and key, but remove any old reference metadata and describe the new original design.
    q.attrib.pop('factoryReference',None)
    q.set('creator','Orbital Trance')
    q.set('tags','Orbital Originals, Trance Pads, '+family)
    q.set('factoryDescription',family+' — '+brief)
    new=binary(q)
    assert parse(new).get('presetKey')==q.get('presetKey') and parse(new).get('presetDisplayName')==name
    assert len(parse(new).findall('PARAM'))==len(p)
    change={k:[orig[k],float(x.get('value'))] for k,x in p.items() if abs(orig[k]-float(x.get('value')))>1e-7}
    return new,change,family,brief

def author(source,dest,report,calibration=None):
    source=pathlib.Path(source);dest=pathlib.Path(dest);report=pathlib.Path(report)
    z=zipfile.ZipFile(source);m=json.loads(z.read('Bank.json'))
    assert sha(source.read_bytes())==BASE and len(m['presets'])==119 and z.testzip() is None
    pad_rows=[r for r in m['presets'] if r['category']=='Pads']
    assert set(R)=={r['name'] for r in pad_rows}==set(FX) and len(pad_rows)==26
    modified={};changes=[]; untouched=[]
    for r in m['presets']:
        before=z.read(r['file']);assert sha(before)==r['sha256']
        if r['category']!='Pads':
            untouched.append({'id':r['id'],'name':r['name'],'sha256':r['sha256']})
            continue
        new,change,family,brief=state(before,r['name'],(calibration or {}).get(r['name'],0))
        assert len(change)>38 and sha(new)!=sha(before)
        previous=r['sha256'];history=set(r.get('previous_sha256s',[]))
        if r.get('previous_sha256'):history.add(r['previous_sha256'])
        history.add(previous)
        r.update(sha256=sha(new),previous_sha256=previous,previous_sha256s=sorted(history),tags='Orbital Originals, Trance Pads, '+family)
        modified[r['file']]=new
        changes.append(dict(id=r['id'],name=r['name'],family=family,description=brief,old_sha256=previous,new_sha256=r['sha256'],changed_params=change))
    assert len(modified)==26 and len(untouched)==93 and len({r['new_sha256'] for r in changes})==26
    m.update(name='Space Infinity Factory — Trance Pads Revoiced',minimum_version='0.9.28')
    dest.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as out:
        for info in z.infolist():
            data=modified.get(info.filename)
            if data is None:data=json.dumps(m,indent=2,ensure_ascii=False).encode() if info.filename=='Bank.json' else z.read(info.filename)
            out.writestr(copy.copy(info),data)
        out.writestr('Documentation/Trance-Pads-0928.json',json.dumps([dict(name=r['name'],family=r['family'],description=r['description']) for r in changes],indent=2))
    with zipfile.ZipFile(dest) as w:
        assert w.testzip() is None
        assert all(sha(w.read(r['file']))==r['sha256'] for r in m['presets'])
        assert all(w.read(r['file'])==z.read(r['file']) for r in m['presets'] if r['category']!='Pads')
        assert all(w.read(r['file'])!=z.read(r['file']) for r in pad_rows)
    proof={'original_archive_sha256':BASE,'refreshed_archive_sha256':sha(dest.read_bytes()),'factory_count':119,'changed_pad_states':26,'untouched_states':93,'pad_changes':changes,'unchanged':untouched,'calibration_db':calibration or {}}
    report.parent.mkdir(parents=True,exist_ok=True)
    report.write_text(json.dumps(proof,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    print('FACTORY PAD AUTHORING PASS: 26 original changed Pads, 93 byte-identical non-Pads; SHA256',proof['refreshed_archive_sha256'])
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('source');p.add_argument('destination');p.add_argument('report');p.add_argument('--calibration');a=p.parse_args()
    author(a.source,a.destination,a.report,json.loads(pathlib.Path(a.calibration).read_text()) if a.calibration else None)
