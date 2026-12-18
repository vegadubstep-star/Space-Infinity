"""Check actual native audit provenance, report every preset, create level-matched comparisons."""
import collections,hashlib,json,math,pathlib,statistics,sys,wave,zipfile
from revoice_factory_0925 import recipes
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
cal=json.loads((qa/'calibration'/'design-calibration_1.json').read_text());assert len(cal)==73 and all(r['passed'] for r in cal),(len(cal),[r['name'] for r in cal if not r['passed']])
rows=[];issues=[];macro_count=0;cpu_count=0
families=recipes();body_groups=collections.defaultdict(list)
band_names=('sub_40_120_fraction','warm_120_350_fraction','body_350_800_fraction','presence_800_2000_fraction','definition_2000_5000_fraction','air_5000_plus_fraction')
def body_total(metrics):return sum(float(metrics[k]) for k in band_names[:3])
def combined_body_db(metrics):
    return 10*math.log10(max(1e-12,body_total(metrics))/max(1e-12,float(metrics[band_names[3]])+float(metrics[band_names[4]])))
def band_db(metrics,reference,key):return 10*math.log10(max(1e-12,float(metrics[key]))/max(1e-12,float(reference[key])))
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
    family=families[name]['family']
    bands={'baseline':{key:dd[key] for key in band_names},'candidate_a':{key:d[key] for key in band_names},'candidate_b':{key:ad[key] for key in band_names}}
    delta=float(d['body_to_presence_db'])-float(dd['body_to_presence_db'])
    combined_delta=combined_body_db(d)-combined_body_db(dd)
    sub_delta=band_db(d,dd,'sub_40_120_fraction')
    rows[-1].update(family=family,band_fractions=bands,body_120_800_vs_presence_delta_db=delta,body_40_800_vs_presence_delta_db=combined_delta,sub_fraction_delta_db=sub_delta)
    category='focused_leads' if family in ('hard','anthem','makina','morph') else 'warm_pads' if family in ('pad','drone','choir') else 'plucks_and_stabs' if family in ('pluck','morphpluck','morphstab','stab','arp') else 'bass' if family in ('bass','subbass','reese','fmbass') else 'other'
    body_groups[category].append({'name':name,'lower_mid_delta_db':delta,'combined_delta_db':combined_delta,'sub_delta_db':sub_delta})
    # Relative, register-aware diagnostics; never force airy or acid patches
    # to become bass-heavy, or let a fatter sub conceal a hollow lower mid.
    if category in ('focused_leads','warm_pads','plucks_and_stabs') and delta < -4.5:
        issues.append({'name':name,'errors':['severe lower-mid regression vs exact baseline: %.2f dB'%delta]})
    # Technical gate: reject severe cancellation or near-full-scale base performance;
    # do not replace missing evidence with an automated aesthetic score.
    if d['mono_loss_db'] < -6:issues.append({'name':name,'errors':['dry mono loss > 6 dB']})
    if d['peak']>.99 or w['peak']>.99:issues.append({'name':name,'errors':['musical performance peak exceeds .99']})
assert macro_count==2975 and cpu_count==252,(macro_count,cpu_count)
body_summary={group:{'patches':len(entries),**{key:statistics.median(e[key] for e in entries) for key in ('lower_mid_delta_db','combined_delta_db','sub_delta_db')}} for group,entries in body_groups.items()}
for group in ('focused_leads','warm_pads','plucks_and_stabs'):
    stats=body_summary[group]
    if stats['combined_delta_db']<0 or stats['lower_mid_delta_db']<-.25:
        issues.append({'name':group,'errors':['median body did not improve without losing lower mids',stats]})
if body_summary['bass']['sub_delta_db']<0:
    issues.append({'name':'bass','errors':['median 40-120 Hz share fell vs baseline',body_summary['bass']]})
summary={'body_balance':body_summary,'original_states':len(orig),'candidate_states':len(a),'alternative_states':len(b),'calibration_cases':len(cal),'macro_positions':macro_count,'cpu_matrix_cases':cpu_count,'issues':issues,'subjective_approval':'not performed','source_commit':__import__('os').environ.get('GITHUB_SHA'),'workflow_run':__import__('os').environ.get('GITHUB_RUN_ID')}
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
