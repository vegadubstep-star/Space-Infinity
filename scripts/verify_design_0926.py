"""Check actual native audit provenance, report every preset, create level-matched comparisons."""
import collections,hashlib,json,math,pathlib,sys,wave,zipfile
qa=pathlib.Path(sys.argv[1]);release=qa.parent;bank=pathlib.Path(sys.argv[2]);dst=release/'audit';dst.mkdir(exist_ok=True)
def bank_rows(p):
    with zipfile.ZipFile(p) as z:return {r['name']:r for r in json.loads(z.read('Bank.json'))['presets']}
def read(kind,bankpath):
    rows=json.loads((qa/kind/f'collection-design-{kind}_1.json').read_text())
    expected=bank_rows(bankpath);mapped={r['name']:r for r in rows}
    assert len(rows)==len(expected)==119 and set(mapped)==set(expected),(kind,len(rows),len(expected))
    for name,r in mapped.items():
        m=r['metrics'];assert m['native_input_sha256']==expected[name]['sha256'],(kind,name,'input hash')
        assert 'dry' in m and 'wet' in m
    return mapped
orig=read('baseline',qa/'Factory-0925-Original.zip');a=read('candidate',bank);b=read('alternative',qa/'Factory-0926-Alternative.zip')
cal=json.loads((qa/'calibration'/'design-calibration_1.json').read_text());assert len(cal)==68 and all(r['passed'] for r in cal),(len(cal),[r['name'] for r in cal if not r['passed']])
rows=[];issues=[];macro_count=0;cpu_count=0
for name,row in a.items():
    old,alt=orig[name],b[name];d=row['metrics']['dry'];w=row['metrics']['wet'];dd=old['metrics']['dry'];ad=alt['metrics']['dry']
    for x in (old,row,alt):
        if not x['passed']:issues.append({'name':name,'group':x['group'],'errors':x['failures']})
    macro=row['metrics']['macros'];assert len(macro)==5 and all(len(m['positions'])==5 for m in macro)
    macro_count+=sum(len(m['positions']) for m in macro);cpu_count+=len(row['metrics'].get('cpu_matrix',[]))
    # Matched loudness adjustment (negative attenuation only) keeps relative level meaningful.
    target=min(dd['lufs'],d['lufs'],ad['lufs'])
    rows.append({'name':name,'category':row['metrics']['category'],'bpm':row['metrics']['bpm'],'old_dry_lufs':dd['lufs'],'candidate_a_dry_lufs':d['lufs'],'candidate_b_dry_lufs':ad['lufs'],
    'match_attenuation_db':{'original':target-dd['lufs'],'candidate_a':target-d['lufs'],'candidate_b':target-ad['lufs']},
    'old_centroid_hz':dd['centroid_hz'],'a_centroid_hz':d['centroid_hz'],'b_centroid_hz':ad['centroid_hz'],
    'old_mid_fraction':dd['mid_fraction'],'a_mid_fraction':d['mid_fraction'],'b_mid_fraction':ad['mid_fraction'],
    'a_mono_loss_db':d['mono_loss_db'],'a_low_band_correlation':d['low_band_correlation'],'a_peak':max(w['peak'],d['peak']),
    'a_pre_safety_peak':max(w['pre_safety_peak'],d['pre_safety_peak']),'dry_cpu_pct':d['mean_callback_realtime_pct'],'wet_cpu_pct':w['mean_callback_realtime_pct'],
    'old_cpu_pct':dd['mean_callback_realtime_pct'],'b_cpu_pct':ad['mean_callback_realtime_pct'],'subjective_approval':'not performed'})
    # Technical gate: reject severe cancellation or near-full-scale base performance;
    # do not replace missing evidence with an automated aesthetic score.
    if d['mono_loss_db'] < -6:issues.append({'name':name,'errors':['dry mono loss > 6 dB']})
    if d['peak']>.99 or w['peak']>.99:issues.append({'name':name,'errors':['musical performance peak exceeds .99']})
assert macro_count==2975 and cpu_count==252,(macro_count,cpu_count)
summary={'original_states':len(orig),'candidate_states':len(a),'alternative_states':len(b),'calibration_cases':len(cal),'macro_positions':macro_count,'cpu_matrix_cases':cpu_count,'issues':issues,'subjective_approval':'not performed','source_commit':__import__('os').environ.get('GITHUB_SHA'),'workflow_run':__import__('os').environ.get('GITHUB_RUN_ID')}
(dst/'Design-QA-Summary.json').write_text(json.dumps(summary,indent=2))
(dst/'Preset-Comparison.json').write_text(json.dumps(rows,indent=2))
for k in ('baseline','candidate','alternative','calibration'):
    for p in (qa/k).glob('*.json'):(dst/p.name).write_bytes(p.read_bytes())
# Independent level-matched excerpts for each family; apply attenuation in signed 24-bit PCM.
def attenuate(src,dest,db):
    with wave.open(str(src),'rb') as x:
        assert x.getsampwidth()==3
        params=x.getparams();samples=x.readframes(x.getnframes())
    g=10**(db/20);data=bytearray(len(samples))
    for i in range(0,len(samples),3):
        val=int.from_bytes(samples[i:i+3],'little',signed=True);data[i:i+3]=int(round(val*g)).to_bytes(3,'little',signed=True)
    with wave.open(str(dest),'wb') as x:x.setparams(params);x.writeframes(data)
match=qa/'Level-Matched-Comparisons';match.mkdir(exist_ok=True)
names={'Apex Meridian','Steel Horizon','Afterburner Signal','Prism Pluck','Glass Tide','Wide Horizon','Analog Stratus','Lunar Choir','Midnight Carrier','Silicate Air','Rolling Voltage','Black Diode','Chrome Siren','Anthem Clock'}
for row in rows:
    name=row['name']
    if name not in names:continue
    for folder,key in [('baseline','original'),('candidate','candidate_a'),('alternative','candidate_b')]:
        files=list((qa/folder/'Audio').glob('*_'+name+'_dry.wav'));assert len(files)==1,(name,folder)
        attenuate(files[0],match/(name+'_'+key+'.wav'),row['match_attenuation_db'][key])
# Validate actual audio count before authorizing preview, including every new mono fold.
for kind,expected in [('baseline',238),('candidate',357),('alternative',119)]:
    assert len(list((qa/kind/'Audio').glob('*.wav')))==expected,(kind,expected)
print(json.dumps(summary,indent=2))
if issues:raise SystemExit('Design QA requires review; no Complete ZIP authorized')
