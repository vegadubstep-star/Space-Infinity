#!/usr/bin/env python3
"""Deterministic 0.9.24 factory refresh from the checked-in 0.9.23 bank.
Retains factory identity, prior hashes, custom wavetables, slots, MIDI, and macro labels.
All values are physical host units, including the embedded SpaceStack state.
"""
import collections, hashlib, json, math, pathlib, struct, sys, xml.etree.ElementTree as ET, zipfile, zlib
ALPHABET='.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+'
def sha(b): return hashlib.sha256(b).hexdigest()
def parse(b):
    assert b[:4]==b'VC2!' and b[-1:]==b'\0' and struct.unpack_from('<I',b,4)[0]==len(b)-9
    return ET.fromstring(b[8:-1])
def binary(root):
    b=ET.tostring(root,encoding='utf-8',xml_declaration=True)
    return b'VC2!'+struct.pack('<I',len(b))+b+b'\0'
def decode(s):
    n,b=s.split('.',1); out=bytearray(); v=bits=0
    for c in b:
        v|=ALPHABET.index(c)<<bits;bits+=6
        if bits>=8:out.append(v&255);v>>=8;bits-=8
    assert len(out)==int(n)
    return bytes(out)
def encode(b):
    v=bits=0;out=[]
    for ch in b:
        v|=ch<<bits;bits+=8
        while bits>=6:out.append(ALPHABET[v&63]);v>>=6;bits-=6
    if bits:out.append(ALPHABET[v&63])
    return str(len(b))+'.'+''.join(out)
# Explicit sound-design briefs: A wave, B wave (NOT follow-index),
# octave A/B, taps A/B, cutoff, resonance, attack/release seconds,
# warp A/B and amounts, mix, slow motion target, motion Hz, depth,
# rack space duration/mix. All patches stay polyphonic and ≤8 taps.
PADS={
'Afterimage Vault':(30,3,0,0,3,1,1850,.12,.38,2.8,0,0,0,0,.27,'wavetableScan',.13,.10,4.2,22),
'Analog Stratus':(1,6,0,0,3,3,1180,.13,.52,2.1,3,.19,0,0,.43,'osc1WarpAmount',.19,.13,2.7,17),
'Convergence':(0,3,0,0,5,1,1950,.15,.30,2.4,0,0,0,0,.30,'cutoff',.11,.09,3.2,20),
'Crimson Orbit':(46,3,-1,0,3,1,720,.18,.70,3.4,0,0,0,0,.27,'cutoff',.075,.12,4.8,23),
'Eighth Light':(1,2,0,1,3,1,2100,.14,.42,2.2,3,.24,0,0,.29,'osc1WarpAmount',.28,.18,3.4,20),
'Far Meridian':(15,3,0,-1,3,1,1100,.17,.75,3.3,0,0,0,0,.32,'cutoff',.09,.13,4.6,22),
'First Light':(0,6,0,1,5,1,3300,.08,.23,2.0,0,0,0,0,.30,'cutoff',.16,.08,3.0,20),
'Fracture Choir':(10,12,0,0,3,1,2400,.14,.48,3.6,0,0,0,0,.36,'mix',.15,.10,5.2,26),
'Glacial Beam':(19,20,0,1,3,1,4400,.10,.82,3.7,0,0,0,0,.21,'cutoff',.09,.10,5.4,25),
'Glass Sanctuary':(8,19,0,0,3,1,3200,.19,.38,3.1,1,.055,0,0,.25,'osc1WarpAmount',.12,.045,4.4,22),
'Ice Cathedral':(48,12,0,1,3,1,4600,.12,.75,4.0,0,0,0,0,.30,'mix',.08,.08,5.6,26),
'Living Current':(1,14,0,0,3,3,1650,.27,.37,2.3,3,.29,0,0,.34,'osc1WarpAmount',.24,.15,3.5,19),
'Low Altitude Choir':(11,3,0,-1,3,1,1080,.15,.85,3.9,0,0,0,0,.40,'cutoff',.07,.08,5.3,25),
'Midnight Carrier':(7,3,-1,0,3,1,590,.12,.65,3.0,2,.13,0,0,.38,'cutoff',.08,.10,3.9,18),
'Open Water':(38,6,0,0,3,3,2600,.07,.55,3.2,0,0,0,0,.36,'osc2Width',.12,.10,4.2,24),
'Quiet Parallax':(1,38,0,0,3,1,1250,.14,.82,3.0,3,.14,0,0,.32,'osc1WarpAmount',.11,.15,3.8,22),
'Saffron Float':(16,6,0,0,3,3,2400,.11,.36,2.5,0,0,0,0,.44,'cutoff',.15,.10,3.4,20),
'Silicate Air':(3,8,0,1,3,1,3800,.09,.74,3.5,0,0,0,0,.35,'mix',.09,.10,4.8,23),
'Silk Foundry':(6,1,0,0,5,1,1350,.16,.55,2.6,0,0,3,.24,.32,'osc2WarpAmount',.18,.12,3.4,19),
'Soft Apparition':(2,11,0,0,3,1,2100,.08,.93,4.0,0,0,0,0,.40,'mix',.08,.08,5.6,27),
'Starfield Crossing':(20,3,1,0,1,3,5600,.11,.34,3.0,0,0,0,0,.52,'cutoff',.17,.09,4.6,23),
'Velvet Atlas':(6,16,0,0,3,3,1750,.13,.60,2.9,0,0,0,0,.39,'cutoff',.115,.09,3.8,19),
'Wide Horizon':(0,1,0,0,5,3,4100,.10,.22,2.5,0,0,3,.16,.34,'osc2WarpAmount',.21,.10,4.0,22),
'Polar Chorus':(1,3,0,0,3,3,1850,.12,.40,3.2,3,.21,0,0,.35,'osc1WarpAmount',.14,.15,4.5,24),
'Lunar Choir':(10,11,0,0,3,1,1800,.16,.70,3.7,0,0,0,0,.42,'mix',.10,.09,5.3,25),
'Nebula Strings':(48,1,0,1,3,1,4000,.08,.46,2.8,0,0,3,.20,.28,'osc2WarpAmount',.16,.11,4.4,23),
}
def clamp(v,lo,hi):return max(lo,min(hi,v))
def main(source,dest):
    with zipfile.ZipFile(source) as z:
        bank=json.loads(z.read('Bank.json'));assert bank['minimum_version']=='0.9.23' and len(bank['presets'])==119 and bank['id']=='OT_Factory_Batch'
        changes=[];files={};names=set()
        for r in bank['presets']:
            name,cat=r['name'],r['category'];assert name not in names;names.add(name)
            old=z.read(r['file']);assert sha(old)==r['sha256'];root=parse(old)
            nodes={e.get('id'):e for e in root.findall('PARAM')}; before={k:float(e.get('value')) for k,e in nodes.items()}
            def get(k):return float(nodes[k].get('value'))
            def setv(k,v):
                assert k in nodes,k
                nodes[k].set('value',format(v,'.8g'))
            def batch(**kw):
                for k,v in kw.items():setv(k,v)
            # A small headroom reserve is preferable to maxing the safety limiter.
            ref=get('presetReferenceGain');prev_taps=sum(get(f'osc{i}Unison')*get(f'osc{i}Enabled') for i in (1,2))
            pad=cat=='Pads'
            batch(declickEnabled=1,outputSafety=1,subPan=0)
            if pad:
                a,b,oa,ob,ua,ub,fc,q,attack,release,wa,ma,wb,mb,mix,target,hz,depth,decay,wet=PADS[name]
                batch(characterFilterMode=0,wave=a,osc2Wave=b+1,osc1Enabled=1,osc2Enabled=1,osc1Octave=oa,osc2Octave=ob,osc1Semitone=0,osc2Semitone=0,osc1Tune=-2,osc2Tune=3,
                      osc1Gain=-6.5,osc2Gain=-11.5,mix=mix,osc1Unison=ua,osc2Unison=ub,osc1Stack=0,osc2Stack=0,osc1Width=.68 if ua>1 else 0,osc2Width=.54 if ub>1 else 0,
                      osc1Detune=.17 if ua>3 else .11,osc2Detune=.12,osc1Rand=.28,osc2Rand=.35,osc1Warp=wa,osc1WarpAmount=ma,osc2Warp=wb,osc2WarpAmount=mb,
                      osc1WarpEnvelope=0,osc2WarpEnvelope=0,osc1WarpSpread=.07 if wa else 0,osc2WarpSpread=.09 if wb else 0,
                      filterMode=0 if fc>2000 else 4,cutoff=fc,res=q,filterEnvAmount=.55,filterAttack=attack/12,filterDecay=2.8,filterSustain=.82,filterRelease=release/12,
                      attack=attack/12,release=release/12,ampSustain=.83,ampDecay=2.4,padEnvelopeRange=1,ampTimed=1,
                      voiceMode=0,subWave=0,subOctave=-1,subLevel=.07 if oa<0 else .025,lowWeight=.10 if oa<0 else .05,
                      presetReferenceGain=min(13.5,ref-2.6),filterInputDrive=.08,drive=.015,
                      designerLfo1Enabled=1,designerLfo1Speed=hz,designerLfo1Sync=0,designerLfo1Smooth=80,designerLfo1Rise=.70,lfoFlexDepth0_0=depth,lfoFlexPolarity0_0=1,
                      noiseLevel=.018 if name in ('Silicate Air','Glacial Beam','Ice Cathedral','Starfield Crossing') else .003,airPink=1,airHighPass=3400)
                root.set('lfoFlexTarget0_0',target)
                root.set('factoryDescription',f'0.9.24 — evolving {name.lower()} pad; purpose-built harmonic layers, slow movement and controlled space.')
            elif cat=='Bass':
                batch(subWave=0 if name not in ('Reactor Reese','Gearshift Low') else 1,subLevel=clamp(get('subLevel')+.065,.09,.30),routeSub=0,attack=max(get('attack'),.009),lowWeight=min(get('lowWeight'),.22),presetReferenceGain=ref-1.6)
            elif cat=='Acid':
                # Retain acid oscillator, resonance, envelope modulation and mono glide.
                batch(subWave=0,subLevel=min(get('subLevel'),.08),routeSub=0,attack=max(get('attack'),.005),presetReferenceGain=ref-.8)
            elif cat=='Lead':
                # Keep the authored topology; use its actual oscillators and
                # waveform relationships. The mid enhancement is now in DSP.
                batch(subLevel=min(.085,get('subLevel')+.015),lowWeight=min(.22,get('lowWeight')+.035),presetReferenceGain=ref-1.4,
                      filterInputDrive=min(.29,get('filterInputDrive')+.025))
                if get('osc2Enabled') and get('osc2Octave')>get('osc1Octave') and get('osc2Wave') not in (20,21,22,31):
                    setv('osc2Gain',max(-60,get('osc2Gain')-1.2))
                for i in (1,2):
                    if get(f'osc{i}Warp') in (1,4):setv(f'osc{i}WarpAmount',min(.30,get(f'osc{i}WarpAmount')))
            elif cat in ('Pluck','Stabs','Arps & Sequences'):
                batch(attack=max(.004,get('attack')),subLevel=min(get('subLevel'),.13),lowWeight=min(.18,get('lowWeight')),presetReferenceGain=ref-1.0)
                if cat=='Pluck':setv('ampSustain',min(get('ampSustain'),.44))
            else: raise ValueError(cat)
            rack=parse(zlib.decompress(decode(root.attrib['spaceStackRack'])))
            rack_params={e.get('id'):e for e in rack.findall('PARAM')}
            def fx(k,v):
                assert k in rack_params,k
                rack_params[k].set('value',format(v,'.8g'));setv('SS_'+k,v)
            def fv(k):return float(rack_params[k].get('value'))
            for slot in rack.find('Chain'):
                i=int(slot.get('id'))+1;t=int(slot.get('type'));pref=f'S{i}_fx{t}p'
                if t==9: # sync values unchanged; make repeats sit behind the dry source
                    fx(pref+'18',max(fv(pref+'18'),180 if cat=='Bass' else 220))
                    fx(pref+'19',min(fv(pref+'19'),9200 if pad else 7400))
                    fx(pref+'6',min(fv(pref+'6'),42 if pad else 34))
                    fx(pref+'11',min(fv(pref+'11'),23 if pad else 19))
                    fx(pref+'24',max(fv(pref+'24'),17 if pad else 28))
                if t==10: # preserve delay/plate/hall topology; tailor actual wet state
                    fx(pref+'20',max(fv(pref+'20'),240 if pad else 260))
                    fx(pref+'21',min(fv(pref+'21'),11500 if pad else 8500))
                    if pad:
                        fx(pref+'4',decay);fx(pref+'14',wet);fx(pref+'3',clamp(attack*52,18,45))
                        fx(pref+'25',max(fv(pref+'25'),12))
                    else:
                        fx(pref+'4',min(fv(pref+'4'),3.4 if cat=='Lead' else 2.3))
                        fx(pref+'14',min(fv(pref+'14'),18 if cat=='Lead' else 13))
                        fx(pref+'25',max(fv(pref+'25'),26))
                if t==1 and pad: # slow chorus can supply breadth without extra taps
                    pre=f'S{i}_';fx(pre+'rate',clamp(hz*1.5,.11,.44));fx(pre+'mix',clamp(fv(pre+'mix'),14,22))
            new_rack=binary(rack); encoded=encode(zlib.compress(new_rack,6));assert zlib.decompress(decode(encoded))==new_rack
            root.set('spaceStackRack',encoded)
            new=binary(root);assert parse(new).get('presetKey')==parse(old).get('presetKey')
            changed=[k for k in nodes if abs(get(k)-before[k])>1e-7]
            assert changed and get('signatureVoicing')>0 and get('source')==0
            history=set(r.get('previous_sha256s',[]));history.update(h for h in (r.get('previous_sha256'),) if h)
            history.discard(r['sha256'])
            r.update(sha256=sha(new),previous_sha256=r['sha256'],previous_sha256s=sorted(history))
            files[r['file']]=new
            changes.append(dict(name=name,category=cat,changed_parameters=changed,old_taps=prev_taps,new_taps=sum(get(f'osc{i}Unison')*get(f'osc{i}Enabled') for i in (1,2))))
        assert set(PADS)=={r['name'] for r in bank['presets'] if r['category']=='Pads'}
        bank.update(name='Factory Batch - Trance Sound Revision',minimum_version='0.9.24')
        with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as out:
            out.writestr('Bank.json',json.dumps(bank,indent=2))
            for name,data in files.items():out.writestr(name,data)
            for name in z.namelist():
                if name.startswith('Audition-MIDI/'):out.writestr(name,z.read(name))
            out.writestr('Documentation/Validation.json',json.dumps({'presets':119,'method':'State audit only; native audio audit separate','changes':changes},indent=2))
            out.writestr('Documentation/Read-Me.txt','Space Infinity 0.9.24: 119 original IDs and safe migration lineage. 26 purpose-authored pad recipes. Wet settings revised in embedded rack and outer host parameters. Native audio and FL Studio evaluation are separate.')
    with zipfile.ZipFile(dest) as z:
        assert z.testzip() is None and all(sha(z.read(r['file']))==r['sha256'] for r in bank['presets'])
    print('119 states verified;',len(PADS),'distinct pad recipes;',collections.Counter(x['category'] for x in changes))
    print('Configured oscillator taps:',sum(x['old_taps'] for x in changes),'->',sum(x['new_taps'] for x in changes))
if __name__=='__main__':
    source=pathlib.Path(sys.argv[1])
    if sys.argv[2]=='--in-place':
        with zipfile.ZipFile(source) as z: version=json.loads(z.read('Bank.json'))['minimum_version']
        if version=='0.9.24':
            with zipfile.ZipFile(source) as z:
                m=json.loads(z.read('Bank.json'));assert len(m['presets'])==119 and z.testzip() is None and all(sha(z.read(r['file']))==r['sha256'] for r in m['presets'])
            print('0.9.24 factory bank already verified')
        else:
            temp=source.with_name(source.name+'.tmp')
            main(source,temp);temp.replace(source)
    else:
        dest=pathlib.Path(sys.argv[2]);assert source!=dest;main(source,dest)
