"""Independent validation for new Gin source + original Infinity dry
downstream research; no installed plugin, DAW or release claim."""
from pathlib import Path
from collections import defaultdict
import array,csv,hashlib,json,math,statistics,sys
root=Path(sys.argv[1])
local=(root/'gin-grid-single.csv').exists()
if local:
    rows=[]
    traces=[]
    for kind in ('single','eight'):
        rows+=list(csv.DictReader((root/f'gin-grid-{kind}.csv').open()))
        file=root/('gin-traces-single.csv' if kind=='single' else 'gin-traces.csv')
        traces+=list(csv.DictReader(file.open()))
    log=(root/'gin-single.log').read_text()+(root/'gin-eight.log').read_text()
else:
    rows=list(csv.DictReader((root/'gin-grid.csv').open()))
    traces=list(csv.DictReader((root/'gin-traces.csv').open()))
    log=(root/'gin.log').read_text()
assert len(rows)==96 and len({(r['case'],r['taps'],r['pass']) for r in rows})==96
assert len(traces)==75936
assert log.count('exact reblock PCM and explicit final state')==24
by=defaultdict(list); groups=defaultdict(list); sequence=(0,1,1,0)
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
    assert (int(r['source_vector'])>0)==(mode==1)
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
        for k in ('pcm_hash','state_hash','input_hash','note_ages','full_ages','source_values','fade_ages'):
            assert len({r[k] for r in subset})==1,(c,taps,k)
    assert len({r['input_hash'] for r in rows if int(r['case'])==c})==1
raw=[]
for c in (0,8):
    for taps in (1,8):
        hashes=[]
        for pa in range(4):
            r=next(r for r in rows if (int(r['case']),int(r['taps']),int(r['pass']))==(c,taps,pa))
            path=root/f'gin-raw-case{c}-taps{taps}-pass{pa}.f32'
            data=path.read_bytes();assert len(data)==int(r['components'])*4
            h=hashlib.sha256(data).hexdigest();hashes.append(h)
            raw.append({'name':path.name,'bytes':len(data),'sha256':h})
            if pa==0:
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
        assert len(set(hashes))==1
pooled=[]
for (c,taps,mode,full),a in sorted(groups.items()):
    r=next(r for r in rows if int(r['case'])==c)
    budget=1000*int(r['block'])/int(r['rate'])
    pooled.append({'case':c,'taps':taps,'mode':mode,'full':full,'budget':budget,**stats(a,budget)})
with (root/'gin-pooled.csv').open('w',newline='') as f:
    wr=csv.DictWriter(f,list(pooled[0]));wr.writeheader();wr.writerows(pooled)
summary={'notice':'Separate dry core with new Gin-derived saw/square tables, 4x, original analogue downstream; no VST3, host decimation or DAW. No legacy bit-equivalence claim.','rows':len(rows),'traces':len(traces),'raw_pcm':raw,'reblocks':24,'components':sum(int(r['components']) for r in rows),'source_values':sum(int(r['source_values']) for r in rows),'pooled':pooled}
(root/'gin-verified.json').write_text(json.dumps(summary,indent=2))
print(f'Independently verified {len(rows)} rows, {len(traces)} raw timing traces, {len(raw)} raw PCM files, 24 reblocks, counts, source coverage and stereo metrics. All deadline misses retained.')
