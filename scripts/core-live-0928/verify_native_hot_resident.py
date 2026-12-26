"""Verify standalone native runner raw callback traces and PCM samples.
This is not the installed plugin, host-rate audio, or a Windows release test."""
from pathlib import Path
import csv,hashlib,json,math,statistics,sys
root=Path(sys.argv[1])
rows=list(csv.DictReader((root/'core-grid.csv').read_text().splitlines()))
trace=list(csv.DictReader((root/'core-traces.csv').read_text().splitlines()))
assert len(rows)==96 and len({(r['case'],r['pass']) for r in rows})==96
groups={}
for r in trace:
    k=(r['case'],r['pass'])
    t=groups.setdefault(k,[])
    assert int(r['callback'])==len(t)
    t.append(r)
def quantile(times,q):
    return sorted(times)[max(0,math.ceil(len(times)*q)-1)]
def near(a,b):return math.isclose(float(a),float(b),rel_tol=3e-8,abs_tol=1e-8)
def stats(time,deadline):
    return dict(count=len(time),misses=sum(t>deadline for t in time),mean=statistics.fmean(time),
        p50=quantile(time,.5),p95=quantile(time,.95),p99=quantile(time,.99),p999=quantile(time,.999),max=max(time))
for r in rows:
    p=groups[r['case'],r['pass']]; t=[float(x['ms']) for x in p]
    budget=1000.*int(r['block'])/int(r['rate'])
    assert all(x['mode']==r['mode'] and near(x['budget'],budget) for x in p)
    full=[float(x['ms']) for x in p if x['full']=='1']
    a=stats(t,budget);f=stats(full,budget)
    for k,v in a.items(): assert near(r['callbacks' if k=='count' else k],v),(r,k,v)
    for k in ('count','misses','mean','p999','max'):assert near(r['full_callbacks' if k=='count' else 'full_'+k],f[k]),(r,k,f[k])
    assert all(int(r[k])==0 for k in ('new','delete','rejected'))
    assert all(int(r[k])==1 for k in ('pcm_exact','state_exact','final_silent'))
    assert int(r['peak'])==24 and int(r['peak_released'])>=16 and all(int(r[k])==32 for k in ('ons','offs','retired'))
    assert int(r['scalar_ages'])+int(r['vector_ages'])==int(r['note_ages'])
    if r['mode']!='0':assert 0<int(r['math_fallbacks'])==int(r['math_values'])
    if r['mode']!='0':assert int(r['vector_ages'])>0
    if r['mode']=='3':assert int(r['resident_builds'])==int(r['resident_flushes'])>0 and int(r['resident_reuses'])>0
    else:assert all(int(r[k])==0 for k in ('resident_builds','resident_reuses','resident_flushes'))
    assert float(r['caller_cpu_ms'])>=0 and float(r['process_cpu_ms'])>=0
raw=[]
for case in map(str,range(12)):
    rs=[r for r in rows if r['case']==case]
    assert [r['mode'] for r in sorted(rs,key=lambda r:int(r['pass']))]==['0','1','2','3','3','2','1','0']
    assert all(len(set(r[k] for r in rs))==1 for k in ('input_hash','pcm_hash','state_hash','components','note_ages','released_ages','full_ages') if k in rs[0])
    if case in ('0','8'):
        sha=[]
        for r in rs:
            p=root/f"core-raw-case{case}-pass{r['pass']}.f32"
            assert p.stat().st_size==int(r['components'])*4
            h=hashlib.sha256(p.read_bytes()).hexdigest();sha.append(h)
            raw.append({'name':p.name,'bytes':p.stat().st_size,'sha256':h})
        assert len(set(sha))==1
pooled=[]
for case in range(12):
    for mode in range(4):
        rs=[r for r in rows if int(r['case'])==case and int(r['mode'])==mode]
        for name,isfull in [('all',False),('24-active-at-least16-released-no-events',True)]:
            times=[float(t['ms']) for r in rs for t in groups[r['case'],r['pass']] if not isfull or t['full']=='1']
            p=stats(times,float(rs[0]['budget']))
            pooled.append(dict(case=case,mode=mode,group=name,rate=int(rs[0]['rate']),block=int(rs[0]['block']),budget=float(rs[0]['budget']),**p))
with (root/'core-pooled.csv').open('w',newline='') as file:
    w=csv.DictWriter(file,fieldnames=list(pooled[0]));w.writeheader();w.writerows(pooled)
(root/'core-verified.json').write_text(json.dumps(dict(notice='Standalone two independent single-tap oscillators at full 4x. Not actual plugin, host-rate decimated signal, unison, DAW or installer. Deadline misses are retained.',rows=len(rows),traces=len(trace),raw_pcm=raw,pooled=pooled),indent=2))
print(f'Verified {len(rows)} rows, {len(trace)} actual traces and 16 raw PCM files; all timing misses preserved.')
