"""Independent validation for new Gin source + original Infinity dry
downstream research; no installed plugin, DAW or release claim."""
from pathlib import Path
from collections import defaultdict
import array,csv,hashlib,json,math,statistics,sys
root=Path(sys.argv[1])
rows=list(csv.DictReader((root/'gin-grid.csv').open()))
traces=list(csv.DictReader((root/'gin-traces.csv').open()))
log=(root/'gin.log').read_text()
assert len(rows)==144 and len({(r['case'],r['taps'],r['pass']) for r in rows})==144
assert len(traces)==113904
assert log.count('exact reblock PCM and explicit final state')==24
by=defaultdict(list); groups=defaultdict(list); sequence=(1,4,5,5,4,1)
for t in traces:
    by[(t['case'],t['taps'],t['pass'])].append(t)
def quant(x,p):return sorted(x)[min(len(x)-1,math.ceil(len(x)*p)-1)]
def close(a,b):return math.isclose(float(a),float(b),rel_tol=1e-8,abs_tol=2e-8)
def stats(a,budget):
    return {'callbacks':len(a),'misses':sum(v>budget for v in a),'mean':statistics.mean(a),'p50':quant(a,.50),'p95':quant(a,.95),'p99':quant(a,.99),'p999':quant(a,.999),'max':max(a)}
for r in rows:
    case,taps,pa,mode=map(int,(r['case'],r['taps'],r['pass'],r['mode']))
    assert taps in (1,8) and mode==sequence[pa]
    assert all(int(r[k])==1 for k in ('pcm_exact','state_exact','final_silent'))
    assert all(int(r[k])==0 for k in ('new','delete','rejected'))
    assert int(r['peak'])==24 and int(r['peak_released'])>=16
    assert all(int(r[k])==32 for k in ('ons','offs','retired'))
    assert int(r['source_values'])==int(r['note_ages'])*2*taps
    assert int(r['source_vector'])>0
    assert int(r['source_cohort'])==(int(r['vector_ages'])*2*taps if mode>=4 else 0)
    if mode>=4:assert int(r['source_cohort'])>0
    assert int(r['vector_math_values'])>0
    if mode==5:assert int(r['vector_math_fallbacks'])<int(r['vector_math_values'])
    else:assert int(r['vector_math_fallbacks'])==int(r['vector_math_values'])
    assert float(r['ref_relative_db'])<=-100 and float(r['ref_max_abs'])<=1e-5 and float(r['ref_step_error'])<=1e-5 and float(r['ref_phase_error'])<=1e-5
    assert abs(float(r['ref_rms_delta_db']))<1e-4 and abs(float(r['ref_mono_delta_db']))<1e-4 and abs(float(r['ref_corr_delta']))<1e-5
    assert int(r['vector_ages'])+int(r['scalar_ages'])==int(r['note_ages'])
    assert float(r['process_cpu_ms'])>=0 and float(r['caller_cpu_ms'])>=0
    trace=by[(r['case'],r['taps'],r['pass'])]
    assert len(trace)==int(r['callbacks'])
    assert all(int(t['callback'])==i and int(t['mode'])==mode for i,t in enumerate(trace))
    budget=1000*int(r['block'])/int(r['rate'])
    assert close(r['budget'],budget) and all(close(t['budget'],budget) for t in trace)
    a=[float(t['ms']) for t in trace];f=[float(t['ms']) for t in trace if int(t['full'])]
    assert f and all(math.isfinite(v) and v>=0 for v in a)
    for k,v in stats(a,budget).items():assert close(r[k],v),(case,taps,pa,k,r[k],v)
    for k,v in stats(f,budget).items():
        if k in ('callbacks','misses','mean','p999','max'):assert close(r['full_'+k],v),(case,taps,pa,k)
    groups[(case,taps,mode,0)]+=a;groups[(case,taps,mode,1)]+=f
for c in range(12):
    for taps in (1,8):
        subset=[r for r in rows if int(r['case'])==c and int(r['taps'])==taps]
        for k in ('input_hash','note_ages','full_ages','source_values','fade_ages'):
            assert len({r[k] for r in subset})==1,(c,taps,k)
        for modes in ((1,4),(5,)):
            for k in ('pcm_hash','state_hash'):
                assert len({r[k] for r in subset if int(r['mode']) in modes})==1,(c,taps,modes,k)
        for r in subset:
            if int(r['mode'])!=5:assert float(r['ref_max_abs'])==0 and float(r['ref_phase_error'])==0
    assert len({r['input_hash'] for r in rows if int(r['case'])==c})==1
if len(sys.argv)>2:
    prior=list(csv.DictReader(Path(sys.argv[2]).open()))
    for r in rows:
        if int(r['mode'])!=1:continue
        old=next(p for p in prior if p['case']==r['case'] and p['taps']==r['taps'] and int(p['mode'])==1)
        for k in ('pcm_hash','input_hash','state_hash','note_ages','source_values','full_ages'):
            assert r[k]==old[k],(r['case'],r['taps'],k,r[k],old[k])
raw=[]
for c in (0,8):
    for taps in (1,8):
        hashes=[]
        for pa in range(6):
            r=next(r for r in rows if (int(r['case']),int(r['taps']),int(r['pass']))==(c,taps,pa))
            path=root/f'gin-raw-case{c}-taps{taps}-pass{pa}.f32'
            data=path.read_bytes();assert len(data)==int(r['components'])*4
            h=hashlib.sha256(data).hexdigest();hashes.append(h)
            raw.append({'name':path.name,'bytes':len(data),'sha256':h})
            if True:
                samples=array.array('f');samples.frombytes(data)
                if sys.byteorder!='little':samples.byteswap()
                assert all(math.isfinite(v) for v in samples)
                ll=rr=lr=mono=0.;peak=step=pl=pr=0.
                for i in range(0,len(samples),2):
                    l,q=samples[i],samples[i+1]
                    ll+=l*l;rr+=q*q;lr+=l*q;mono+=(l+q)**2*.25
                    peak=max(peak,abs(l),abs(q));step=max(step,abs(l-pl),abs(q-pr))
                    pl,pr=l,q
                metrics={'correlation':lr/math.sqrt(ll*rr),'rms':math.sqrt((ll+rr)/len(samples)), 'mono_rms':math.sqrt(mono/(len(samples)/2)),'peak_abs':peak,'max_step':step}
                for k,v in metrics.items():assert close(r[k],v),(c,taps,k,r[k],v)
        assert hashes[0]==hashes[1]==hashes[4]==hashes[5] and hashes[2]==hashes[3]
        r=next(r for r in rows if (int(r['case']),int(r['taps']),int(r['pass']))==(c,taps,2))
        a=array.array('f');a.frombytes((root/f'gin-raw-case{c}-taps{taps}-pass0.f32').read_bytes())
        b=array.array('f');b.frombytes((root/f'gin-raw-case{c}-taps{taps}-pass2.f32').read_bytes())
        if sys.byteorder!='little':a.byteswap();b.byteswap()
        se=ss=ma=ms=0.;prev=[0.,0.]
        for i,(x,y) in enumerate(zip(a,b)):
            d=y-x;se+=d*d;ss+=x*x;ma=max(ma,abs(d));ms=max(ms,abs(d-prev[i%2]));prev[i%2]=d
        rel=10*math.log10(se/ss) if se else -999.
        assert close(r['ref_relative_db'],rel) and close(r['ref_max_abs'],ma) and close(r['ref_step_error'],ms)

pooled=[]
for (c,taps,mode,full),a in sorted(groups.items()):
    r=next(r for r in rows if int(r['case'])==c)
    budget=1000*int(r['block'])/int(r['rate'])
    pooled.append({'case':c,'taps':taps,'mode':mode,'full':full,'budget':budget,**stats(a,budget)})
with (root/'gin-bounded-pooled.csv').open('w',newline='') as f:
    wr=csv.DictWriter(f,list(pooled[0]));wr.writeheader();wr.writerows(pooled)
summary={'notice':'Separate full-rate Gin-derived dry-core comparison: mode 1 exact current time-axis source, mode 4 exact fused note-cohort source and vector profiles, mode 5 deliberately bounded approximate math and weights. No actual plug-in/decimation/DAW/release qualification.','rows':len(rows),'traces':len(traces),'raw_pcm':raw,'reblocks':24,'components':sum(int(r['components']) for r in rows),'source_values':sum(int(r['source_values']) for r in rows),'max_abs':max(float(r['ref_max_abs']) for r in rows),'max_step_error':max(float(r['ref_step_error']) for r in rows),'worst_relative_db':max(float(r['ref_relative_db']) for r in rows),'max_phase_error':max(float(r['ref_phase_error']) for r in rows),'pooled':pooled}
(root/'gin-bounded-verified.json').write_text(json.dumps(summary,indent=2))
print(f'Independently verified {len(rows)} rows, {len(traces)} raw timing traces, {len(raw)} raw PCM files, 24 reblocks, counts, source coverage and stereo metrics. All deadline misses retained.')
