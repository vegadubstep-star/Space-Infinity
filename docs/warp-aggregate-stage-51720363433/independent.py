"""Recompute and cross-check native profile outputs, raw traces, retained PCM."""
import csv,hashlib, pathlib,sys,wave,re,json
import numpy as np
d,out=map(pathlib.Path,sys.argv[1:3])
out.mkdir(parents=True,exist_ok=True)
def read(p):
    with p.open(newline='') as f:return list(csv.DictReader(f))
def write(name,rows):
    with (out/name).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def one(folder,pat):
    rows=list(folder.glob(pat));assert len(rows)==1,(folder,pat,rows)
    return rows[0]
def cmp(a,b):
    assert np.isclose(float(a),float(b),rtol=0,atol=1e-9),(a,b)
groups={(int(r['rate']),int(r['pass_number']),int(r['scenario']),int(r['active']),int(r['released']),int(r['midi_events'])):r for r in read(d/'stage-groups.csv')}
parity={(int(r['rate']),int(r['pass_number']),int(r['scenario'])):r for r in read(d/'parity.csv')}
callbacks={(int(r['rate']),int(r['pass_number']),int(r['scenario'])):r for r in read(d/'callbacks.csv')}
full=[];allrows=[];whole=[];coverage=[];matched=[];pcm=[];nc=0
for rate in [48000,96000]:
    block=rate//375
    for p,mode in enumerate((1,3,4,4,3,1)):
        folder=d/f'{rate}-pass{p}-mode{mode}'
        log=(folder/'native-run.log').read_text()
        assert len(re.findall(r'QA_WARP_LATENCY,\d+,'+str(rate)+','+str(109 if rate==48000 else 157),log))==9
        assert len(re.findall(r'QA_AGGREGATE_MODE,\d+,1,32',log))==9
        assert len(re.findall(r'QA_AMP_DEPENDENCIES,\d+,1',log))==9
        for sc in [44,46,47,48,49,50,51,52,53]:
            k=(rate,p,sc); row=callbacks[k];pa=parity[k]
            assert all(int(row[x])==v for x,v in dict(block=block,voices=16,notes=8,callbacks=2250,peak_active=24,peak_released=16,final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items())
            assert pa['exact_prior_G']=='True' and pa['pcm_sha256']==pa['prior_G_sha256']==parity[(rate,0,sc)]['pcm_sha256']
            wp=d/f'{rate}-pass0-mode1'/f'render-0-8-{sc}.wav'
            if p==0:
                with wave.open(str(wp),'rb') as w:
                    assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(rate,2,3,rate*6)
                    dg=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
                assert dg==pa['pcm_sha256'];pcm.append(dict(rate=rate,scenario=sc,sha256=dg))
            raw=read(one(folder,f'callback-trace-{rate}-{block}-16-8-{sc}-0-*.csv'))
            st=read(one(folder,f'stage-callback-trace-{rate}-{block}-16-8-{sc}-0-*.csv'))
            assert len(raw)==len(st)==2250
            gr={}
            for i,(a,r) in enumerate(zip(raw,st)):
                assert int(a['index'])==int(r['index'])==i
                for f in ['active','released','midi_events','thread_cycles']:assert int(a[f])==int(r[f])
                assert float(a['milliseconds'])==float(r['wall_ms']) and float(a['deadline_ms'])==float(r['deadline_ms'])
                assert int(r['host_total_calls'])==1 and int(r['rendered_frames'])==block
                assert int(r['sampled_frames'])==(block//16 if mode>=3 else 0)
                gr.setdefault(tuple(int(r[f]) for f in ('active','released','midi_events')),[]).append(r)
            nc+=len(st)
            deadline=1000*block/rate
            wall=np.array([float(r['wall_ms']) for r in st]);assert int((wall>deadline).sum())==int(row['misses'])
            whole.append(dict(rate=rate,scenario=sc,pass_number=p,profile_mode=mode,mean_ms=wall.mean(),p50_ms=np.percentile(wall,50),p95_ms=np.percentile(wall,95),p99_ms=np.percentile(wall,99),p999_ms=np.percentile(wall,99.9),max_ms=wall.max(),misses=int((wall>deadline).sum()),n=len(st)))
            for g,rr in gr.items():
                if len(rr)<3:continue
                v=groups.pop(k+g)
                w=np.array([float(r['wall_ms']) for r in rr])
                vals=dict(mean_ms=w.mean(),p50_ms=np.percentile(w,50),p95_ms=np.percentile(w,95),p99_ms=np.percentile(w,99),p999_ms=np.percentile(w,99.9),max_ms=w.max(),n=len(w),misses=int((w>deadline).sum()),median_raw_cycles=np.median([int(r['thread_cycles']) for r in rr]))
                vals.update({x:np.median([int(r[x]) for r in rr]) for x in rr[0] if x.endswith('_ns')})
                vals.update({x:sum(int(r[x]) for r in rr) for x in rr[0] if x.endswith('_calls')})
                for x,y in vals.items():cmp(v[x],y)
                allrows.append(v)
                if g==(24,16,0):
                    assert len(rr)==2111
                    for r in rr:
                        expected=24*block//16 if mode>=3 else 0
                        assert int(r['aggregate_mirror16_route_calls'])==int(r['aggregate_pwm16_route_calls'])==expected
                        for x in ('prepare','tick','output'):assert int(r['aggregate_'+x+'_nested_calls'])==(2*expected if mode==4 else 0)
                        assert int(r['aggregate_event_nested_calls'])==int(r['aggregate_wrap_route_calls'])+int(r['aggregate_split_route_calls'])
                    full.append(v)
                    coverage.append(dict(rate=rate,scenario=sc,pass_number=p,profile_mode=mode,n=len(rr),**{x:vals[x] for x in vals if x.endswith('_route_calls') or x.startswith('aggregate_') and x.endswith('_calls')}))
assert nc==243000 and len(groups)==0 and len(full)==108 and len(pcm)==18
write('full-cohorts.csv',full);write('whole-callbacks.csv',whole);write('coverage.csv',coverage);write('retained-wav-check.csv',pcm)
for rate in [48000,96000]:
 for mode in [1,3,4]:
    a=[r for r in whole if r['rate']==rate and r['profile_mode']==mode]
    b=[r for r in full if int(r['rate'])==rate and int(r['profile_mode'])==mode]
    print(rate,mode,len(a),sum(r['n'] for r in a),sum(r['misses'] for r in a),sum(int(r['misses']) for r in b),np.mean([r['mean_ms'] for r in a]),max(r['max_ms'] for r in a))
print('raw rows',nc,'matched cohorts',len(allrows),'exact retained WAVs',len(pcm),'reported parity',len(parity))
