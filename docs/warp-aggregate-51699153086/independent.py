"""Independently recheck the downloaded native artifact, not the summary CSV."""
import pathlib,sys,csv,wave,hashlib,math
import numpy as np
d=pathlib.Path(sys.argv[1]); out=pathlib.Path(sys.argv[2])
def read(f):
    with f.open(newline='') as h:return list(csv.DictReader(h))
rows=read(d/'callbacks.csv'); metrics=read(d/'metrics.csv'); pooled=read(d/'pooled.csv'); pairs=read(d/'paired-quality.csv')
assert len(rows)==len(metrics)==40 and len(pooled)==40 and len(pairs)==10
samples={};hashes={};trace={};results=[]
for r in rows:
    h,p,sc=int(r['rate']),int(r['pass_number']),int(r['scenario']);m=r['mode']
    f=d/f'{h}-pass{p}-{m}'
    with wave.open(str(f/f'render-0-8-{sc}.wav'),'rb') as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getnframes())==(2,3,h,h*6)
        data=w.readframes(w.getnframes())
    digest=hashlib.sha256(data).hexdigest()
    assert digest==next(x['pcm_sha256'] for x in metrics if (int(x['rate']),int(x['pass_number']),int(x['scenario']))==(h,p,sc))
    k=(h,m,sc)
    if k in hashes:assert hashes[k]==digest
    else:
        z=np.frombuffer(data,np.uint8).reshape(-1,3).astype(np.int32)
        samples[k]=((z[:,0]+256*z[:,1]+65536*z[:,2]+8388608)%16777216-8388608).reshape(-1,2).astype(np.float64)
        hashes[k]=digest
    f1,=f.glob(f'callback-trace-{h}-{h//375}-16-8-{sc}-0-*.csv')
    rr=read(f1);assert len(rr)==2250
    assert [int(x['index']) for x in rr]==list(range(2250))
    full=[x for x in rr if (x['active'],x['released'],x['midi_events'])==('24','16','0')]
    assert len(full)==2111
    times=np.array([float(x['milliseconds']) for x in rr])
    assert int(r['misses'])==np.count_nonzero(times>8/3)
    assert all(int(r[x])==v for x,v in [('peak_active',24),('peak_released',16),('final_active',24),('final_released',16),('new_calls',0),('delete_calls',0),('new_bytes',0)])
    trace.setdefault(k,[]).extend(rr)
for r in pooled:
    h,sc,m=int(r['rate']),int(r['scenario']),r['mode'];rr=trace[h,m,sc]
    if r['group']=='full_no_midi':rr=[x for x in rr if (x['active'],x['released'],x['midi_events'])==('24','16','0')]
    t=np.array([float(x['milliseconds']) for x in rr])
    vals=[len(t),t.mean(),*np.percentile(t,[50,95,99,99.9]),t.max(),np.count_nonzero(t>8/3)]
    cols=['n','mean_ms','p50_ms','p95_ms','p99_ms','p999_ms','max_ms','misses']
    assert np.allclose(vals,[float(r[x]) for x in cols],rtol=1e-12,atol=1e-12)
    results.append(dict(rate=h,scenario=sc,mode=m,group=r['group'],**dict(zip(cols,vals))))
for r in pairs:
    h,sc=int(r['rate']),int(r['scenario']);a=samples[h,'R',sc];b=samples[h,'E',sc]
    rel=10*math.log10(np.mean((a-b)**2)/np.mean(a*a))
    assert abs(rel-float(r['relative_waveform_db']))<1e-10 and not r['flags']
assert len(trace)==20 and sum(len(v) for v in trace.values())==90000
for h in (48000,96000):
    for m in 'RE':
        p=[x for x in results if x['rate']==h and x['mode']==m and x['group']=='all']
        print(h,m,'mean',np.mean([x['mean_ms'] for x in p]),'miss',sum(x['misses'] for x in p),'per-case p999',[(x['scenario'],round(x['p999_ms'],4)) for x in p])
with out.open('w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=list(results[0]));w.writeheader();w.writerows(results)
print('Verified 40 same-format WAV digests, exact repeats within mode, 90,000 callback rows, 40 pooled rows and 10 relative PCM results.')
