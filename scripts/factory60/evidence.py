"""Bind release evidence to the measured shipping payloads; fail on regressions."""
from pathlib import Path
import argparse, collections, gzip, hashlib, itertools, json, math, statistics

ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('shipping', type=Path)
p.add_argument('core', type=Path)
p.add_argument('cpu', type=Path)
p.add_argument('--baseline', type=Path, required=True)
p.add_argument('--inventory', type=Path, required=True)
p.add_argument('--old-inventory', type=Path, required=True)
a = p.parse_args()
out = ROOT / 'docs/factory60'
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
read = lambda f: json.loads(f.read_text())
def write(name, value):
    (out / name).write_text(json.dumps(value, indent=2) + '\n')

catalogue = read(ROOT / 'native-vst3/Presets/Factory60/Catalogue.json')
expected = {int(r['id'][1:]): r for r in catalogue['presets']}
inputs = read(a.shipping / 'INPUTS.json')
assert inputs['bank_sha256'] == catalogue['bank_sha256']
assert inputs['resources_sha256'] == sha(ROOT / 'native-vst3/Samples/Mapped/Infinity_Reference_Pack60.zip')
groups = {g: read(a.shipping / (g + '.json')) for g in ('max', 'controls-max')}
scenes, flags = [], []
for group, rows in groups.items():
    assert len(rows) == 60 and {r['id'] for r in rows} == set(expected)
    for r in rows:
        assert r['passed'] and not r['failures'], (group, r['name'], r['failures'])
        assert r['name'] == expected[r['id']]['name']
        assert r['metrics']['native_input_sha256'] == expected[r['id']]['sha256']
        if group == 'controls-max':
            assert r['metrics']['fresh_instance_per_render']
            assert all(r['metrics'][k]['audible_change'] for k in ('freeMacro0', 'freeMacro1', 'freeMacro2', 'macro0', 'macro1', 'macro2'))
        else:
            assert all('key'+str(k)+'_normal' in r['metrics'] for k in (36,48,60,72,84))
            if expected[r['id']]['category'] in ('Leads','Stabs'):
                assert all(k in r['metrics'] for k in ('open_0','open_50','open_100','sweep'))
            if expected[r['id']]['category']=='Piano & Keys':
                assert all('velocity127_'+k in r['metrics'] for k in ('freeMacro0','freeMacro1','freeMacro2','macro0','macro1','macro2'))
        for label, m in r['metrics'].items():
            if not isinstance(m, dict) or 'peak' not in m:
                continue
            assert m['finite'] and m['pre_safety_peak'] < .93 and m['true_peak_4x'] < 1, (r['name'],label,'headroom')
            scene = dict(id=r['id'], name=r['name'], group=group, scene=label, left_right_db=m['left_right_db'], mono_loss_db=m['mono_loss_db'], low_band_correlation=m['low_band_correlation'])
            scenes.append((scene,m))
            if abs(m['left_right_db']) > 2 or m['mono_loss_db'] < -3 or m['low_band_correlation'] < -.1:
                flags.append(scene)
    compressed = gzip.compress(json.dumps(rows,separators=(',', ':')).encode(), mtime=0)
    (out / ('NATIVE_RENDER_AUDIT.json.gz' if group == 'max' else 'MACRO_AUDIT.json.gz')).write_bytes(compressed)
assert not flags, flags
write('BALANCE_PHASE.json', dict(input=inputs, scenes=len(scenes), unresolved_flags=len(flags), flags=flags,
    thresholds=dict(maximum_absolute_left_right_db=2, minimum_mono_loss_db=-3, minimum_low_band_correlation=-.1),
    maximum_absolute_left_right_db=max(abs(m['left_right_db']) for _,m in scenes),
    minimum_mono_loss_db=min(m['mono_loss_db'] for _,m in scenes),
    minimum_low_band_correlation=min(m['low_band_correlation'] for _,m in scenes),
    scene_results=[s for s,_ in scenes],
    scope='Repeated single notes, four-note chords in five registers, all-six macro extremes, individual endpoints, Open midpoint/sweeps and full-velocity individual piano macros. Stereo effects may intentionally decorrelate highs; these are screening limits, not a guarantee for all possible performances.'))

# Core measurements deliberately override all output calibration and ambience.
# Keep their separate input identity rather than relabelling an earlier bank.
core = read(a.core / 'curation.json')
core_inputs = read(a.core / 'INPUTS.json')
assert len(core)==60 and all(r['passed'] for r in core)
assert core_inputs['resources_sha256']==inputs['resources_sha256']
if core_inputs['bank_sha256']==inputs['bank_sha256']:
    assert {r['id'] for r in core}==set(expected)
    assert all(r['metrics']['native_input_sha256']==expected[r['id']]['sha256'] and r['name']==expected[r['id']]['name'] for r in core)
recipes=read(ROOT/'native-vst3/Presets/Factory60/Recipes.json')
ignored={'presetReferenceGain','gain','presetTrim'}
if core_inputs['bank_sha256']!=inputs['bank_sha256']:
    pre=read(a.core/'PRECALIBRATION_RECIPES.json')
    for old,new in zip(pre,recipes):
        assert old['name']==new['name']
        assert {k:v for k,v in old['settings'].items() if k not in ignored}=={k:v for k,v in new['settings'].items() if k not in ignored}
        assert all(old.get(k)==new.get(k) for k in ('factory_map','sample_state','routes'))
cos=lambda x,y:sum(i*j for i,j in zip(x,y))/max(1e-30,math.sqrt(sum(i*i for i in x)*sum(j*j for j in y)))
pairs=[]
for x,y in itertools.combinations(core,2):
    metrics={k:cos(x['metrics'][k]['spectrum'],y['metrics'][k]['spectrum']) for k in ('dry','body','bright')}
    metrics['dry_envelope']=cos(x['metrics']['dry']['envelope'],y['metrics']['dry']['envelope'])
    pairs.append(dict(ids=[x['id'],y['id']],names=[x['name'],y['name']],similarity=metrics,score=min(metrics[k] for k in ('dry','body','bright'))))
    assert x['metrics']['dry']['audio_left_sha256']!=y['metrics']['dry']['audio_left_sha256'], 'Identical core audio'
pairs.sort(key=lambda r:r['score'],reverse=True)
reviews=[]
for pair in pairs[:30]:
    x,y=(recipes[i-1] for i in pair['ids'])
    differences={k:[x['settings'].get(k),y['settings'].get(k)] for k in sorted(set(x['settings'])|set(y['settings'])) if k not in ignored and x['settings'].get(k)!=y['settings'].get(k)}
    pair['source_differences']={k:[x.get(k),y.get(k)] for k in ('factory_map','sample_state') if x.get(k)!=y.get(k)}
    pair['setting_differences']=differences
    reviews.append(pair)
write('CORE_SIMILARITY.json',dict(shipping_bank_sha256=inputs['bank_sha256'],core_input=core_inputs,
    compared_pairs=len(pairs), identical_core_audio_pairs=0,
    scope='Same played fundamental, ambience disabled; dry, sustained-envelope and opened-filter views. Input hashes are retained; output-only calibration is overridden in these views. Spectral cosine is a screening tool; related supersaws or instrument articulations can remain close.',
    nearest_pairs=reviews))

old_inv,new_inv=read(a.old_inventory),read(a.inventory)
fields=('id','type','minimum','maximum','host_default','choices')
assert old_inv['parameter_count']==new_inv['parameter_count']==10555
differences=[(x['id'],y['id']) for x,y in zip(old_inv['parameters'],new_inv['parameters']) if any(x.get(k)!=y.get(k) for k in fields)]
assert not differences,differences
write('PARAMETER_COMPATIBILITY.json',dict(parameter_count=10555,same_ids_order_defaults_ranges_and_choices=True,
    baseline_version=old_inv['native_version'],shipping_version=new_inv['native_version'],
    baseline_sha256=sha(a.old_inventory),shipping_inventory_sha256=sha(a.inventory),fields=list(fields),
    notes='Init values intentionally select held-chord mode; published host defaults and saved project parameter identities remain unchanged. Internal VST3 identity and install path retained.'))

baseline=read(a.baseline/'performance_1.json');current=read(a.cpu/'performance_1.json');release=read(a.cpu/'release-pressure_1.json')
assert len(current)==len(baseline)==18 and len(release)==2 and all(r['passed'] for r in current+baseline+release)
comparison=[]
for x,y in zip(baseline,current):
    assert x['name']==y['name']
    b,c=x['metrics']['cpu_ratio'],y['metrics']['cpu_ratio']
    comparison.append(dict(name=x['name'],old_ratio=b,new_ratio=c,relative=c/b))
release_ratio=release[1]['metrics']['cpu_ratio']/release[0]['metrics']['cpu_ratio']
assert release_ratio<1, 'Released-voice budget does not improve stress workload'
write('CPU_COMPARISON.json',dict(synthesis_oversampling=4,core_reference=comparison,
    median_relative=statistics.median(r['relative'] for r in comparison),
    overlapping_release=dict(adaptive_off_ratio=release[0]['metrics']['cpu_ratio'],adaptive_on_ratio=release[1]['metrics']['cpu_ratio'],relative=release_ratio,
        description='Same current engine and new voicing; two seven-voice oscillators, x3/two-second release, 24 repeated four-note chords, 48 kHz / 128 frames.'),
    evidence_sha256={str(f):sha(f) for f in (a.baseline/'performance_1.json',a.cpu/'performance_1.json',a.cpu/'release-pressure_1.json')},
    limitations='Single cloud CPU benchmark, isolated from compilation and other renders. Held-note load can still be high with large unison counts. The adaptive budget shortens quiet released notes under pressure; it does not reduce oversampling or discard held notes.'))
assert read(out/'RESOURCE_VALIDATION.json')['passed']
write('VALIDATION.json',dict(version='0.9.14',status='local_passed',presets=60,input=inputs,
    categories=dict(collections.Counter(r['category'] for r in recipes)),native_render_failures=0,macro_failures=0,
    audio_scenes=len(scenes),core_views=180,individual_macro_checks=360,
    maximum_pre_safety_peak=max(m['pre_safety_peak'] for _,m in scenes),
    maximum_reconstructed_true_peak_4x=max(m['true_peak_4x'] for _,m in scenes),
    calibration_target=.89,windows_validation=dict(status='pending'),
    scope='Measured shipping payloads at velocity127, repeated notes, sustained chords, five registers, all-macro extremes, Open midpoint/sweeps and full-velocity individual piano macros; individual piano touch audibility at velocity100. No claim of unlimited polyphony or every possible user modification. Windows native/installer evidence is appended by the release job. Owner FL Studio audition remains pending.'))
print('Shipping evidence passed:',len(scenes),'audio scenes, 360 macro endpoints, 180 core views, 10555 parameter definitions.')
