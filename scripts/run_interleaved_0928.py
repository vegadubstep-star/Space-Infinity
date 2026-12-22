"""Compare two actual binaries repeatedly on the same runner (ABBA).
Does not replace full/timed/native acceptance matrix; preserve raw records.
"""
import csv, hashlib, json, os, pathlib, shutil, statistics, subprocess, sys, time
root=pathlib.Path('native-vst3/build/SpaceInfinitySmoke_artefacts')
names={'Space Infinity Smoke','SpaceInfinitySmoke','Space Infinity Smoke.exe','SpaceInfinitySmoke.exe'}
candidates=[p.resolve() for p in root.rglob('*') if p.is_file() and p.name in names]
assert len(candidates)==1,candidates
candidate=candidates[0]
base=pathlib.Path(os.environ['RUNNER_TEMP'])/('infinity-0928-baseline'+candidate.suffix)
out=pathlib.Path('release/realtime/interleaved').resolve();out.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
if len(sys.argv)>1 and sys.argv[1]=='--save-baseline':
    shutil.copy2(candidate,base)
    assert sha(candidate)==sha(base)
    (out/'baseline-sha.json').write_text(json.dumps({'baseline_sha256':sha(base)},indent=2))
    sys.exit(0)
saved=json.loads((out/'baseline-sha.json').read_text())['baseline_sha256']
assert base.is_file() and sha(base)==saved and sha(candidate)!=saved
env=dict(os.environ,INFINITY_RT_INTERLEAVE='1');env.pop('INFINITY_RT_TARGETED',None)
runs=[]
for ordinal,which in enumerate(('before','after','after','before')):
    directory=out/f'{ordinal}-{which}';directory.mkdir()
    exe=base if which=='before' else candidate
    start=time.monotonic()
    subprocess.run([str(exe),'--realtime-stress-0928',str(directory)],env=env,check=True,timeout=600)
    rows=list(csv.DictReader((directory/'callbacks.csv').open(newline='')))
    assert len(rows)==32,(which,len(rows))
    for rate in (48000,96000):
        for wave in (0,37):
            conditions={(int(r["scenario"]),float(r["detune"])) for r in rows if
                int(r["rate"])==rate and int(r["wave"])==wave and int(r["block"])==128 and
                int(r["voices"])==16 and int(r["notes"])==8}
            assert {(0,0.),(0,.75),(0,1.),(2,.75),(13,.75)} <= conditions
    long=[r for r in rows if int(r["scenario"])==23]
    assert len(long)==2 and {int(r["wave"]) for r in long}=={0,37}
    for r in long:
        assert (int(r["rate"]),int(r["block"]),int(r["voices"]),int(r["notes"]))==(48000,128,16,8)
        assert int(r["callbacks"])>=2250 and int(r["peak_active"])==24 and int(r["peak_released"])>=16
        assert not any(int(r[k]) for k in ("new_calls","new_bytes","delete_calls"))
    runs.append(dict(kind=which,ordinal=ordinal,cases=rows,elapsed_seconds=time.monotonic()-start))
keys=('rate','block','voices','notes','scenario','wave','detune')
for t in runs:
    assert [tuple(r[k] for k in keys) for r in t['cases']]==[tuple(r[k] for k in keys) for r in runs[0]['cases']]
summary=[]
for i,row in enumerate(runs[0]['cases']):
    record={k:row[k] for k in keys}
    for side in ('before','after'):
        observations=[r['cases'][i] for r in runs if r['kind']==side]
        for field in ('mean_ms','p50_ms','p95_ms','p99_ms','p999_ms','max_ms','misses','p999_slack_ms','worst_slack_ms','callbacks'):
            record[f'{side}_{field}_trials']=[float(x[field]) for x in observations]
            record[f'{side}_{field}_median']=statistics.median(record[f'{side}_{field}_trials'])
        record[f'{side}_total_callbacks']=sum(record[f'{side}_callbacks_trials'])
        record[f'{side}_total_misses']=sum(record[f'{side}_misses_trials'])
        record[f'{side}_p999_trial_range_ms']=max(record[f'{side}_p999_ms_trials'])-min(record[f'{side}_p999_ms_trials'])
    for field in ('mean_ms','p50_ms','p95_ms','p99_ms','p999_ms','max_ms'):
        record[f'{field}_median_gain_percent']=100*(1-record[f'after_{field}_median']/record[f'before_{field}_median'])
    summary.append(record)
report=dict(baseline_sha256=saved,candidate_sha256=sha(candidate),sequence=['before','after','after','before'],runs=runs,summary=summary,
    warning='30 compact (including 12 detune conditions) and 2 six-second overlapping chord diagnostic cases; not pooled percentile estimates. Separate binary starts; ABBA helps identify timing drift but hosted scheduling and CPU clocks are uncontrolled. Never replaces full native/real DAW validation.')
(out/'comparison.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='runs'},indent=2))
