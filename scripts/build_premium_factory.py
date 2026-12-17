#!/usr/bin/env python3
"""Upgrade the authored 119-patch Research Edition without changing the sound recipes.
Usage: build_premium_factory.py RESEARCH.zip ORIGINAL_INSTALLER.zip OUTPUT.zip
The previous installer is needed for safe lineage matching on bank import.
"""
import argparse, collections, csv, hashlib, io, json, re, struct, zipfile
import xml.etree.ElementTree as ET
from pathlib import Path

def digest(b): return hashlib.sha256(b).hexdigest()
def xml(b):
    assert b[:4]==b'VC2!' and b[-1:]==b'\0' and struct.unpack('<I',b[4:8])[0]==len(b)-9
    return ET.fromstring(b[8:-1])
def params(root):
    p={n.attrib['id']:n.attrib['value'] for n in root.findall('PARAM')}
    assert len(p)==len(root.findall('PARAM'))
    return p
def patch(b, strength):
    data=b[8:-1]
    data,n=re.subn(rb'(<PARAM\s+id="engineMode"\s+value=")[^"]+(")',rb'\g<1>0\g<2>',data)
    assert n==1
    assert b'signatureVoicing' not in data
    end=b'</PARAMETERS>';assert data.endswith(end)
    data=data[:-len(end)]+f'<PARAM id="signatureVoicing" value="{strength:.2f}" />'.encode()+end
    return b'VC2!'+struct.pack('<I',len(data))+data+b'\0'

def profile(category,p):
    # Explicitly derived from each patch's existing tone recipe, not random values.
    def f(k): return float(p[k])
    taps=[int(f('osc1Unison')) if f('osc1Enabled') else 0,int(f('osc2Unison')) if f('osc2Enabled') else 0]
    base,lo,hi={
      'Bass':(.42,.33,.49),'Acid':(.36,.26,.40),'Lead':(.63,.49,.75),
      'Pluck':(.49,.39,.56),'Stabs':(.51,.40,.58),'Pads':(.65,.53,.73),
      'Arps & Sequences':(.47,.38,.54)}[category]
    # Wider carriers benefit from the key-tracked ensemble/mono body; driven
    # and resonant carriers need less additional colour. FM/warp remains authored.
    weight=.025*min(4,max(0,max(taps)-1))
    if category in ('Bass','Acid','Pluck','Arps & Sequences'):weight*=.4
    drive=.12*max(0,f('filterInputDrive')-.15)+.07*f('drive')
    resonance=.10*max(0,f('res')-.27)
    warp=.025 if (f('osc1Warp')!=0 or f('osc2Warp')!=0) else 0
    lab=.035 if f('analogueLabEnabled') else 0
    strength=round(max(lo,min(hi,base+weight-drive-resonance-warp-lab)),2)
    return strength,sum(taps)

def main():
    ap=argparse.ArgumentParser();ap.add_argument('research');ap.add_argument('original');ap.add_argument('output');a=ap.parse_args()
    with zipfile.ZipFile(a.original) as outer:
        original=zipfile.ZipFile(io.BytesIO(outer.read('Space-Infinity-Factory-Batch.zip')))
    shipped=json.loads(original.read('Bank.json'))
    hashes={r['id']:digest(original.read(r['file'])) for r in shipped['presets']}
    assert all(hashes[r['id']]==r['sha256'] for r in shipped['presets'])
    with zipfile.ZipFile(a.research) as src:
        bank=json.loads(src.read('Bank.json'));assert bank['format']=='SPACE_INFINITY_BANK_V2' and bank['id']=='OT_Factory_Batch' and len(bank['presets'])==119
        bank.update(name='Factory Batch - Premium Engine',minimum_version='0.9.23')
        audit=[];files={};seen=set()
        for r in bank['presets']:
            assert r['id'] not in seen;seen.add(r['id'])
            old=src.read(r['file']);assert digest(old)==r['sha256'];root=xml(old);p=params(root)
            assert p['source']=='0' and 'signatureVoicing' not in p
            assert all(float(p[k])==1 for k in ('cleanVCO','modernUnison','manualUnison','ensembleUnison','stereoFilterUpgrade','ampTimed','outputSafety'))
            assert float(p['engineMode'])==0 or (float(p['analogueLabEnabled'])==0 and float(p['analogueCharacter'])==0)
            strength,taps=profile(r['category'],p)
            new=patch(old,strength);new_root=xml(new);new_p=params(new_root)
            expected=dict(p,engineMode='0',signatureVoicing=f'{strength:.2f}')
            assert new_p==expected and root.attrib==new_root.attrib
            assert [ET.tostring(n) for n in root if n.tag!='PARAM']==[ET.tostring(n) for n in new_root if n.tag!='PARAM']
            history=set(r.get('previous_sha256s',[]))
            history.update(x for x in (r.get('previous_sha256'),hashes.get(r['id'])) if x)
            previous=r['sha256'];history.discard(previous)
            r.update(sha256=digest(new),previous_sha256=previous,previous_sha256s=sorted(history))
            files[r['file']]=new
            audit.append(dict(id=r['id'],name=r['name'],category=r['category'],previous_engine='Digital' if float(p['engineMode']) else 'Analogue',engine='Analogue',signature=strength,active_configured_taps_before=taps,active_configured_taps_after=taps,filter_mode=p['filterMode'],resonance=p['res'],prefilter_drive=p['filterInputDrive'],old_sha256=previous,new_sha256=r['sha256']))
        c=collections.Counter(r['category'] for r in audit)
        ranges={k:[min(r['signature'] for r in audit if r['category']==k),max(r['signature'] for r in audit if r['category']==k)] for k in c}
        result=dict(presets=len(audit),categories=dict(c),digital_to_analogue=sum(r['previous_engine']=='Digital' for r in audit),all_119_signature_active=True,signature_ranges=ranges,configured_taps_before=sum(r['active_configured_taps_before'] for r in audit),configured_taps_after=sum(r['active_configured_taps_after'] for r in audit),passed=['Unique stable IDs','Original installer and research SHA256 fingerprints verified','JUCE VC2 state framing checked','All preset and rack data unchanged except engineMode and signatureVoicing','Modern unison, clean VCO, stereo filter, timed envelope, output safety flags verified','No extra configured unison taps'],limitations=['State validation, not a real audio render or FL Studio CPU measurement.','Voicing amounts derived from existing parameter recipes; level-matched audition still required.'])
        out=io.StringIO(); w=csv.DictWriter(out,fieldnames=audit[0].keys());w.writeheader();w.writerows(audit)
        readme="""SPACE INFINITY / PREMIUM ENGINE FACTORY BANK
Requires Infinity 0.9.23 or later (premium engine source update). Do not import into 0.9.22.
119 presets. Each one explicitly activates Signature Sound in analogue mode.
Strengths are individual, derived from the preset's existing unison, prefilter drive, resonance, warp and analogue lab settings. No oscillator taps, effects, routing, note timing, reference gains or envelopes were changed.
The bank keeps OT_Factory_Batch and all stable patch IDs; it includes prior shipped SHA256 fingerprints so Infinity can safely update known factory states and back them up, without replacing edited states.
After installing the new plugin, import this ZIP using BANK > Import Bank; leave it zipped. A future installer may include this ZIP as the factory package. The 9 original MIDI examples are included.
This is a programmatic state audit, not proof of track-ready sound or Windows CPU performance. Run the native Infinity Sound Audit (dry-bank mode), then audition dry, wet, and mixed at matched levels in FL Studio. 
"""
        with zipfile.ZipFile(a.output,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as target:
            target.writestr('Bank.json',json.dumps(bank,indent=2))
            for name,data in files.items():target.writestr(name,data)
            target.writestr('Documentation/Preset-Audit.csv',out.getvalue())
            target.writestr('Documentation/Validation.json',json.dumps(result,indent=2))
            target.writestr('Documentation/Read-Me.txt',readme)
            for name in src.namelist():
                if name.startswith('Audition-MIDI/'):target.writestr(name,src.read(name))
        with zipfile.ZipFile(a.output) as verify:
            assert verify.testzip() is None
            for r in bank['presets']:assert digest(verify.read(r['file']))==r['sha256']
        print(json.dumps(result,indent=2))
if __name__=='__main__':main()
