import csv, hashlib, json, pathlib, re, sys, wave
import numpy as np
d,old=map(pathlib.Path,sys.argv[1:])
def read(p):return list(csv.DictReader(p.open(newline='')))
def keyed(rows,fields):return {tuple(r[f] for f in fields):r for r in rows}
cases=(46,44,51,52,53,54,55)
modes='IJJI'
groups=keyed(read(d/'trace-groups.csv'),('rate','scenario','pass_number','group'))
pooled=keyed(read(d/'pooled.csv'),('rate','scenario','mode','group'))
covers=keyed(read(d/'coverage.csv'),('rate','scenario','mode','oscillator'))
metrics=keyed(read(d/'metrics.csv'),('rate','scenario','pass_number'))
prior=keyed(read(old),('rate','scenario'))
pairs=keyed(read(d/'matched-groups.csv'),('rate','scenario','pair','active','released','midi_events'))
field=keyed(read(d/'field-counts.csv'),('rate','scenario','mode'))
def stats(rows,deadline):
    x=np.array([float(r['milliseconds']) for r in rows]);c=np.array([int(r['thread_cycles']) for r in rows])
    return dict(n=len(x),mean_ms=x.mean(),p50_ms=np.percentile(x,50),p95_ms=np.percentile(x,95),p99_ms=np.percentile(x,99),p999_ms=np.percentile(x,99.9),max_ms=x.max(),p999_slack_ms=deadline-np.percentile(x,99.9),worst_slack_ms=deadline-x.max(),misses=(x>deadline).sum(),median_raw_cycles=np.median(c))
def full(rows):return [r for r in rows if (r['active'],r['released'],r['midi_events'])==('24','16','0')]
def equal(row,s):assert all(np.isclose(float(row[k]),v,rtol=0,atol=1e-8) for k,v in s.items()),(row,s)
N=W=C=M=0
for rate in (48000,96000):
    traces={};r=str(rate);deadline=1000/375;block=rate//375
    for p,m in enumerate(modes):
        f=d/f'{rate}-pass{p}-{m}';log=(f/'native-run.log').read_text()
        assert len(re.findall(r'QA_AGG_DIRECT_DEMAND,\d+,1,1',log))==7
        assert len(re.findall(r'QA_DRIVE_DEPENDENCY,\d+,'+str(int(m=='J')),log))==7
        for row in read(f/'callbacks.csv'):
            sc=row['scenario'];assert all(int(row[k])==v for k,v in dict(rate=rate,block=block,voices=16,notes=8,callbacks=2250,peak_active=24,peak_released=16,final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items())
            trace=read(next(f.glob(f'callback-trace-{rate}-{block}-16-8-{sc}-0-*.csv')))
            assert [int(v['index']) for v in trace]==list(range(2250)) and len(full(trace))==2111
            assert all(float(v['thread_cpu_ms'])==-1 for v in trace)
            traces[p,sc]=trace
            for label,rows in [('all',trace),('full_no_midi',full(trace))]:
                s=stats(rows,deadline);equal(groups.pop((r,sc,str(p),label)),s)
                if label=='all':assert s['misses']==int(row['misses'])
            with wave.open(str(f/f'render-0-8-{sc}.wav'),'rb') as w:
                assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(rate,2,3,rate*6)
                digest=hashlib.sha256(w.readframes(rate*6)).hexdigest()
            assert digest==metrics[r,sc,str(p)]['pcm_sha256']
            if (r,sc) in prior:assert digest==prior[r,sc]['expected']
            N+=len(trace);W+=1
    for sc in map(str,cases):
        for m in 'IJ':
            t=[v for p,x in enumerate(modes) if x==m for v in traces[p,sc]]
            for label,rows in [('all',t),('full_no_midi',full(t))]:equal(pooled.pop((r,sc,m,label)),stats(rows,deadline))
        for a,b in ((0,1),(3,2)):
            cohorts={}
            for x,y in zip(traces[a,sc],traces[b,sc]):
                k=tuple(x[f] for f in ('active','released','midi_events'))
                assert k==tuple(y[f] for f in ('active','released','midi_events'))
                cohorts.setdefault(k,[]).append((x,y))
            for k,v in cohorts.items():
                x,y=zip(*v);as_,bs=stats(x,deadline),stats(y,deadline)
                rec=pairs.pop((r,sc,f'{a}-{b}',*k))
                equal(rec,dict(n=len(v),reference_misses=as_['misses'],candidate_misses=bs['misses'],reference_mean_ms=as_['mean_ms'],candidate_mean_ms=bs['mean_ms'],reference_p999_ms=as_['p999_ms'],candidate_p999_ms=bs['p999_ms'],reference_cycles=as_['median_raw_cycles'],candidate_cycles=bs['median_raw_cycles']));M+=1
    for m in 'IJ':
        f=d/f'{rate}-count-{m}';log=(f/'native-run.log').read_text()
        for line in re.findall(r'QA_AGGREGATE_COUNTS,([\d,]+)',log):
            sc,o,*vals=line.split(',');rec=covers.pop((r,sc,m,o))
            expected=6769664*(rate//48000)
            assert int(vals[0])==expected
            assert vals==[rec[x] for x in ('full16_calls','starts','steals','retirements','startup_samples','phase_checks','wraps','splits','backwards')];C+=1
        for line in re.findall(r'QA_AMP_DEMAND_COUNTS,([\d,]+)',log):
            sc,*v=line.split(',');rec=field[r,sc,m];assert v==[rec[x] for x in ('used_decay','omitted_decay','used_release','omitted_release')]
assert not(groups or pooled or covers or pairs)
assert (N,W,C,M)==(126000,56,56,168)
print('verified',N,'timed callback rows',W,'actual WAV PCM digests',C,'coverage rows',M,'matched cohorts; all 112 pass/56 pooled timing rows recomputed')
