"""Read MS-20 program blocks and construct disclosed native interpretations.

This is deliberately separate from exact format conversion: Infinity does not
contain Korg's circuit models or its patch panel. Every source slot and cable
is retained in a private ledger, including anything not reconstructed.
"""
from pathlib import Path
import argparse, collections, hashlib, json, math, struct, sys
import numpy as np
from reconstruct_uploads import Reconstruction, gain_db
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'scripts/anthem-bank'))
import build as bank

def choice(data,slot,value):
    spec=data[str(slot)];index=0
    for low,high in spec['cuts']:
        if value>=high:index+=1
        elif value>low:raise ValueError(f'Choice {slot} lies in an unmeasured transition: {value}')
    return spec['items'][index][1]

def interpolate(points,x,log=False):
    xs,ys=np.asarray(points,dtype=float).T
    return float(np.exp(np.interp(x,xs,np.log(ys))) if log else np.interp(x,xs,ys))

def program_rows(manifest):
    for item in manifest:
        b=Path(item['result']['path']).read_bytes()
        if item['name'].startswith('MS-20'):
            assert b[160:164]==b'bolg' and len(b)==71856,item['name']
            for i in range(32):yield item,i+1,b[2208+i*2048:2208+(i+1)*2048]
        elif item['name'].startswith('LegacyCell'):
            # Embedded tagged MS-20 records carry the same checked framing.
            start=0;index=0
            while True:
                at=b.find(b'prog'+struct.pack('<I',2040),start)
                if at<0:break
                start=at+2048;index+=1
                if len(b[at:at+2048])==2048 and b[at-4:at]==b'VMLK' and b[at+8:at+12] in (bytes.fromhex('00020201'),bytes.fromhex('00040201')):
                    yield item,index,b[at:at+2048]

def main():
    p=argparse.ArgumentParser();p.add_argument('--manifest',type=Path,required=True);p.add_argument('--calibration',type=Path,required=True);p.add_argument('--choices',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True);cal=json.loads(a.calibration.read_text());choices=json.loads(a.choices.read_text())['choices'];rows=[];reports=[];seen={};seen_native={};duplicates=[]
    for item,number,raw in program_rows(json.loads(a.manifest.read_text())):
        assert len(raw)==2048 and raw[:8]==b'prog'+struct.pack('<I',2040)
        source_name=raw[16:48].split(b'\0')[0].decode('cp1252',errors='replace').strip()
        slots=struct.unpack_from('<84f',raw,48);assert all(math.isfinite(x) for x in slots)
        fingerprint=hashlib.sha256(raw[48:452]).hexdigest()
        if fingerprint in seen:
            duplicates.append(dict(source=item['name'],program=number,name=source_name,identical_to=seen[fingerprint]));continue
        seen[fingerprint]=dict(bank=item['name'],program=number,name=source_name)
        if not source_name or source_name.casefold().startswith(('init','default')):continue
        c=Reconstruction(a.out,{});s=c.settings;put=c.set
        def menu(slot):
            try:return choice(choices,slot,slots[slot])
            except ValueError:
                c.issues.append(f'UNRESOLVED older-version choice slot {slot}: saved value {slots[slot]:.7g} lies in an unmeasured transition; preview uses nearest documented item')
                return min(choices[str(slot)]['items'],key=lambda r:abs(r[0]-slots[slot]))[1]
        def matched(key,slot):
            data=cal['matched'][key];return interpolate(data['points'],slots[slot]*10,data.get('log',False))
        cat='Bass' if 'Basses' in item['name'] else 'Pads' if 'Pads' in item['name'] else 'Stabs' if 'SFX' in item['name'] else 'Leads'
        put('source',0);put('ampVelocity',0);put('filterVelocity',0);put('osc1Enabled',slots[8]>1e-5);put('osc2Enabled',slots[9]>1e-5);put('mix',.5 if s['osc2Enabled'] else 0)
        phase=np.arange(2048)/2048;tables=[]
        for i in range(2):
            prefix='osc'+str(i+1);wave=menu(0 if i==0 else 4)
            if wave=='Triangle':table=4*np.abs(phase-.5)-1
            elif wave=='Saw':table=2*phase-1
            elif wave=='Noise':
                table=np.zeros(2048);put('noiseLevel',slots[8]);put(prefix+'Enabled',0)
            else:
                width=matched('MS20VCO_PW',1)/100 if i==0 else .1 if wave=='Pulse 10%' else .5
                table=np.where(phase<width,1.,-1.)
                if wave=='Ring Mod.':c.issues.append('UNSUPPORTED VCO2 ring modulator: pulse preview retained for manual review')
            tables.append(np.tile(table,(32,1))[:,::4])
            footage=menu(2 if i==0 else 6);octave={"32'":-2,"16'":-1,"8'":0,"4'":1,"2'":2}[footage]
            interval=(-12+24*slots[5]) if i else 0
            c.tuning(prefix,octave*12+round(interval),(slots[7]*10-5)*cal['fine_tune_cents_per_unit']+(interval-round(interval))*100)
            put(prefix+'Gain',gain_db(slots[8+i]));put(prefix+'Unison',1);put(prefix+'Detune',0);put(prefix+'Rand',1)
            c.stages[prefix]=dict(status='source waveform, interval and relative level reconstructed',waveform=wave,footage=footage)
        put('wave',30);put('osc2Wave',31);put('wavetableScan',0);put('osc2WTPos',32/63)
        put('filterMode',5);put('cutoff',matched('LP Cutoff',16));put('res',slots[17]*.95);put('filterEnvAmount',slots[19]*6);put('filterInputDrive',.1)
        put('eqEnabled',1);put('eqMode0',4);put('eq0Frequency',matched('HP Cutoff',12));put('eq0Q',.707+slots[13]*5)
        c.stages['filter']=dict(status='matched source cutoff frequencies; native analogue LP plus serial EQ HP',lp_hz=matched('LP Cutoff',16),hp_hz=matched('HP Cutoff',12),source_lp_resonance=slots[17],source_hp_resonance=slots[13])
        c.issues.append('Native analogue and EQ filters are not the Korg circuit models; resonance and envelope amount require audition')
        # There is no measured seconds curve for this older Korg program
        # revision. Do not mistake the calibration's Arturia-normalised EG
        # values for seconds. Use a declared conservative panel interpretation.
        attack=.0005+10*slots[26]**4;decay=.005+8*slots[27]**3;release=.006+3*slots[29]**4
        if cat=='Pads':release=min(.65,release)
        for prefix in ('amp','filter'):
            put('attack' if prefix=='amp' else 'filterAttack',attack);put(prefix+'Hold',min(1,slots[25]**3));put(prefix+'Decay',decay);put(prefix+'Sustain',slots[28]);put('release' if prefix=='amp' else 'filterRelease',release)
        c.issues.append('UNSUPPORTED exact older-revision EG time curves: panel positions mapped to conservative native times; source comparison pending')
        c.stages['envelopes']=dict(status='declared panel-position interpretation, not measured source seconds',source_EG2=list(slots[25:30]),native_attack=attack,native_decay=decay,native_release=release)
        glide=interpolate(cal['glide_seconds']['legacy'],slots[3]*10) if slots[3]>1e-5 else 0
        put('glideTime',glide);put('voiceMode',0 if cat=='Pads' else 2 if glide else 1)
        put('analogueCharacter',min(.35,.08+slots[44]*.15));put('labWarmth',.22);put('labMovement',.02);put('labVariation',.10);put('soundLife',.015)
        hz=cal['mg_hz_line'][0]+cal['mg_hz_line'][1]*slots[21]*10
        if slots[18]>.0001 or slots[10]>.0001:
            put('designerLfo1Enabled',1);put('designerLfo1Sync',0);put('designerLfo1Speed',hz);put('designerLfo1Mode',0);put('designerLfo1CurveEnabled',1);put('designerLfo1CurveCount',3)
            for j,(x,y) in enumerate([(0,0),(.5,1),(1,0)]):put('designerLfo1X'+str(j),x);put('designerLfo1Y'+str(j),y)
            c.route(3,'cutoff',slots[18],True)
            if slots[10]>.0001:c.route(3,'pitchBend',min(1,slots[10]),True)
        c.stages['modulation']=dict(status='MG frequency calibrated; native modulation depth approximation',source_mg_hz=hz)
        cables=[]
        for i in range(17):
            first,second,colour,pad=raw[384+i*4:388+i*4]
            if first==255 and second==255:continue
            cables.append(dict(first=first,second=second,colour=colour))
        if cables:c.issues.append('UNSUPPORTED Korg patch-panel cables: retained in ledger; full modular routing needs manual reconstruction')
        c.stages['patch_panel']=dict(status='recorded for manual reconstruction' if cables else 'no patch cables',cables=cables)
        if slots[14]>.001 or slots[15]>.001:c.issues.append('UNSUPPORTED independent high-pass modulation; static HP cutoff retained')
        c.stages['later_revision_controls']=dict(status='unverified version-specific controls retained without guessing',raw_slots_38_to_83=list(slots[38:]))
        # Factory ambience is an intentional polish layer, independent of the
        # saved core and separately removable in the native rack.
        put('delayEnabled',1);put('echoMode',2);put('echoSyncL',4);put('echoSyncR',5);put('echoLink',0);put('echoMix',.06 if cat=='Bass' else .18);put('delayFeedback',.28);put('delayWetLowGain',-14)
        put('reverbEnabled',1);put('reverb',.06 if cat=='Bass' else .25 if cat=='Pads' else .19);put('reverbSize',.65);put('reverbWetLowGain',-14)
        c.stages['effects']=dict(status='new factory ambience, not copied source FX')
        name=f'Voltage Archive {len(rows)+1:03d}'
        row=dict(name=name,category=cat,tags=f'{cat}, Legacy Analogue Reconstruction',wavetable_file=c.save_tables(tables),creator='Orbital Trance')
        source=dict(name=source_name,bank=item['name'],program=number,file=item['result']['path'],format='Korg MS-20 program block',program_revision=raw[8:12].hex(),sha256=hashlib.sha256(raw).hexdigest(),all_slots=list(slots))
        row,report=c.finish(row,source)
        native_fingerprint=hashlib.sha256(json.dumps([row['settings'],row['routes'],Path(row['wavetable_file']).read_bytes().hex()],sort_keys=True).encode()).hexdigest()
        if native_fingerprint in seen_native:
            duplicates.append(dict(source=item['name'],program=number,name=source_name,reason='source differences only affect unsupported controls; native reconstruction is identical',identical_to=seen_native[native_fingerprint]));continue
        seen_native[native_fingerprint]=dict(bank=item['name'],program=number,name=source_name)
        rows.append(row);reports.append(report)
    (a.out/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');(a.out/'CONVERSION_LEDGER_PRIVATE.json').write_text(json.dumps(reports,indent=2)+'\n');(a.out/'EXACT_SOURCE_DUPLICATES.json').write_text(json.dumps(duplicates,indent=2)+'\n')
    unsupported=[dict(source=x['name'],sha256=hashlib.sha256(Path(x['result']['path']).read_bytes()).hexdigest(),status='unconverted: internal parameter layout or embedded program revision is not verified; no patch invented from its name') for x in json.loads(a.manifest.read_text()) if not x['name'].startswith('MS-20')]
    (a.out/'UNSUPPORTED_SOURCE_FORMATS.json').write_text(json.dumps(unsupported,indent=2)+'\n')
    bank.build(rows,a.out/'Candidates.zip',bank_id='legacyms20review0913',bank_name='INFINITY Legacy Analogue Review')
    print(json.dumps(dict(candidates=len(rows),exact_source_duplicates=len(duplicates),categories=dict(collections.Counter(r['category'] for r in rows)),status='candidate interpretations; native audio and source audition pending'),indent=2))

if __name__=='__main__':main()
