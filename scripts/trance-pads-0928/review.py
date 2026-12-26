#!/usr/bin/env python3
"""Measure native render quality/variation without mistaking effect level or loudness for a new tone."""
import argparse, hashlib, itertools, json, math, pathlib, re, zipfile
from clean_recipes import R
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def cos(a,b):return sum(x*y for x,y in zip(a,b))/max(1e-30,math.sqrt(sum(x*x for x in a)*sum(y*y for y in b)))
def f(v):return float(v)
def file_sha(p):
    with p.open('rb') as h:return hashlib.file_digest(h,'sha256').hexdigest()
def analyze(d,out,strict):
    proof=read(d/'PAD_MIGRATION.json');b=d/'Space-Infinity-Factory-Batch.zip'
    assert file_sha(b)==proof['refreshed_archive_sha256'] and proof['changed_pad_states']==26 and proof['untouched_states']==93
    data=read(d/'collection-premium-dry_1.json')
    assert len(data)==119 and len({r['name'] for r in data})==119
    with zipfile.ZipFile(b) as z:
        manifest=json.loads(z.read('Bank.json'));states={r['name']:r for r in manifest['presets']}
        assert len(states)==119 and set(states)=={r['name'] for r in data}
        assert all(r['metrics']['native_input_sha256']==states[r['name']]['sha256'] for r in data)
    pads={r['name']:r for r in data if r['metrics']['category']=='Pads'}
    assert set(pads)==set(R)
    fails=[];levels=[];corrections={}
    for name,r in pads.items():
        x=r['metrics'];m=x['mid'];w=x['wet_mid'];c=x['chord']
        for k in ('low','mid','high','chord','wet_mid'):
            y=x[k]
            if not y['finite'] or f(y['true_peak_4x'])>=.98 or f(y['rms'])<.005 or f(y['mono_loss_db'])<-6 or abs(f(y['left_right_db']))>4.5:
                fails.append([name,k,'audio/safety',dict(rms=y['rms'],peak=y['true_peak_4x'],mono_loss=y['mono_loss_db'],balance=y['left_right_db'])])
        # Factory presets should sit naturally in a mix, not maximise loudness.
        # Single-note wet RMS floor and loudness, chord headroom and dry note reference.
        if f(c['rms'])<.028 or f(w['rms'])<.012: fails.append([name,'level','quiet',c['rms'],w['rms']])
        if f(c['true_peak_4x'])>.90: fails.append([name,'level','headroom',c['true_peak_4x']])
        # Propose bounded calibration, only apply after approval of a fresh native rerender.
        target=-24 if ('air' in R[name][0].lower() or 'texture' in R[name][0].lower() or 'drone' in R[name][0].lower()) else -22.5
        correction=max(-5,min(5,target-f(m['lufs'])))
        if f(w['rms'])<.018:correction=max(correction,min(5,20*math.log10(.018/max(.0001,f(w['rms'])))))
        correction=min(correction,20*math.log10(.82/max(.001,f(c['true_peak_4x']))))
        corrections[name]=round(correction,2) if abs(correction)>1.5 else 0
        levels.append(dict(name=name,family=R[name][0],dry_mid_lufs=m['lufs'],wet_mid_lufs=w['lufs'],dry_chord_lufs=c['lufs'],dry_chord_peak=c['true_peak_4x'],dry_mid_rms=m['rms'],wet_mid_rms=w['rms'],dry_chord_rms=c['rms'],dry_correlation=m['correlation'],wet_correlation=w['correlation'],dry_mono_loss_db=m['mono_loss_db'],wet_mono_loss_db=w['mono_loss_db'],centroid_hz=m['centroid_hz'],warmth=m['warm_120_350_fraction']+m['body_350_800_fraction'],air=m['air_5000_plus_fraction']))
    pairs=[]
    for a,b in itertools.combinations(pads,2):
        x,y=pads[a]['metrics'],pads[b]['metrics']
        spectral={k:cos(x[k]['spectrum'],y[k]['spectrum']) for k in ('low','mid','high','chord','wet_mid')}
        envelope=cos(x['mid']['envelope'],y['mid']['envelope'])
        similarity=.2*spectral['low']+.28*spectral['mid']+.2*spectral['high']+.18*spectral['chord']+.14*envelope
        pairs.append(dict(a=a,b=b,score=similarity,envelope=envelope,**spectral))
        # Strict only when tone is nearly identical across registers AND contour.
        if min(spectral[k] for k in ('low','mid','high','chord'))>.992 and envelope>.994:
            fails.append([a,b,'near duplicate dry tone and envelope',similarity])
    pairs.sort(key=lambda p:-p['score'])
    stress=(d/'PAD_STRESS.txt').read_text(encoding='utf-8-sig') if (d/'PAD_STRESS.txt').exists() else ''
    cases=[]
    for row in stress.splitlines():
        if not row.startswith('PAD_BANK '):continue
        parts=row.split(' | ');mode=parts[0].split()[1];name=parts[1];values=dict(x.split('=',1) for x in parts[2].split())
        cases.append(dict(name=name,mode=mode,**values))
    if strict:
        assert len(cases)==52 and {(c['name'],c['mode']) for c in cases}=={(n,m) for n in R for m in ('wet','dry')},len(cases)
        assert 'PAD_MIGRATION_PASS old=119 replaced=26 backups=26 unchanged=93' in stress
        assert 'PAD_BANK_RESULT cases=52 failures=0' in stress
        assert all(c['pass']=='1' and c['misses']=='0/480' and c['overlap_misses']=='0' and c['alloc']=='0' and c['frees']=='0' for c in cases)
        # Direct Gin actual route was exercised, not just parameter settings.
        for c in cases:
            if c['name'] in ('First Light','Wide Horizon'):
                assert int(c['tapA'])>0 and int(c['tapB'])>0 and float(c['corr'])<.85, c
        assert all(r['metrics']['core_clean_direct_gin'] is True and r['metrics']['signature_strength']==0 for r in pads.values())
        reuse=read(d/'REUSED_NONPAD_AUDIT.json')
        assert reuse['fresh_native_states']==26 and reuse['reused_native_states']==93

        assert '100% tests passed, 0 tests failed out of 109' in (d/'NATIVE_TESTS.txt').read_text(encoding='utf-8-sig')
    assert all(r['passed'] and not r['failures'] for r in data)
    result=dict(factory_count=119,native_passes=119,pads=26,nonpads_unchanged=93,distinct_pairs=len(pairs),closest_pairs=pairs[:15],levels=levels,proposed_calibration_db=corrections,issues=fails,stress_cases=len(cases),stress=cases)
    out.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({'issues':fails,'closest_pairs':pairs[:7],'levels':levels,'stress_cases':len(cases)},indent=2))
    if strict and fails:raise SystemExit('New pad quality gates not satisfied')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('audit',type=pathlib.Path);p.add_argument('out',type=pathlib.Path);p.add_argument('--strict',action='store_true');a=p.parse_args();analyze(a.audit,a.out,a.strict)
