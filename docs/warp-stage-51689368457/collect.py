"""Independent artifact validation. Usage: collect.py artifact_extracted/warp-stage [previous-F/warp-partial]"""
import csv,sys,pathlib,hashlib,wave,collections
import numpy as np
root=pathlib.Path(sys.argv[1]); out=pathlib.Path(__file__).parent
def read(p):
    return list(csv.DictReader(p.open(newline='')))
def save(name,rows):
    with (out/name).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
cases=44,46,47,48,49
parity=read(root/'parity.csv'); callbacks=read(root/'callbacks.csv'); groups=read(root/'stage-groups.csv')
assert len(callbacks)==len(parity)==60
allrows=[]; checks=[]
for rate in (48000,96000):
    b=rate//375; deadline=1000*b/rate
    for p,m in enumerate((1,3,4,4,3,1)):
        folder=root/f'{rate}-pass{p}-mode{m}'
        for sc in cases:
            cb=next(x for x in callbacks if (int(x['rate']),int(x['scenario']),int(x['pass_number']))==(rate,sc,p))
            f,=folder.glob(f'callback-trace-{rate}-{b}-16-8-{sc}-*.csv')
            g,=folder.glob(f'stage-callback-trace-{rate}-{b}-16-8-{sc}-*.csv')
            raw=read(f); stage=read(g); assert len(raw)==len(stage)==2250
            wall=np.array([float(x['milliseconds']) for x in raw]);full=[]
            for x,y in zip(raw,stage):
                assert all(x[k]==y[k] for k in ('index','active','released','midi_events','thread_cycles'))
                assert abs(float(x['milliseconds'])-float(y['wall_ms']))<.0001
                chunks=int(y['host_chunks']); expected= b//16 if m>=3 else 0
                assert chunks in (1,b//64) and int(y['host_total_calls'])==1 and int(y['rendered_frames'])==b and int(y['sampled_frames'])==expected
                assert all(int(y[k+'_calls'])==chunks for k in ('render_setup','sample_loop','render_after'))
                if x['active']=='24' and x['released']=='16' and x['midi_events']=='0':
                    full.append(x); calls=24*expected
                    assert int(y['clean_mirror16_route_calls'])==int(y['clean_pwm16_route_calls'])==calls and int(y['clean_scalar_route_calls'])==0
                    assert int(y['warp_disjoint_group_route_calls'])+int(y['warp_overlap_group_route_calls'])==(calls*8 if m==4 else 0)
            assert len(full)==2111 and int(cb['misses'])==sum(wall>deadline)
            assert all(int(cb[k])==v for k,v in dict(voices=16,notes=8,peak_active=24,peak_released=16,final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items())
            fw=np.array([float(x['milliseconds']) for x in full])
            gg=next(x for x in groups if all(int(x[k])==v for k,v in dict(rate=rate,scenario=sc,pass_number=p,active=24,released=16,midi_events=0).items()))
            assert int(gg['n'])==len(full) and int(gg['misses'])==sum(fw>deadline)
            allrows.append(dict(rate=rate,scenario=sc,pass_number=p,mode=m,callbacks=len(wall),misses=sum(wall>deadline),mean_ms=wall.mean(),p50_ms=np.percentile(wall,50),p95_ms=np.percentile(wall,95),p99_ms=np.percentile(wall,99),p999_ms=np.percentile(wall,99.9),max_ms=wall.max(),p999_slack=deadline-np.percentile(wall,99.9),worst_slack=deadline-wall.max(),full_count=len(full),full_misses=sum(fw>deadline),full_p999_ms=np.percentile(fw,99.9)))
            d=next(x['pcm_sha256'] for x in parity if all(int(x[k])==v for k,v in dict(rate=rate,scenario=sc,pass_number=p).items()))
            refs={x['pcm_sha256'] for x in parity if int(x['rate'])==rate and int(x['scenario'])==sc}
            assert refs=={d}
            if p==0:
                with wave.open(str(folder/f'render-0-8-{sc}.wav'),'rb') as w:
                    assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(rate,2,3,rate*6)
                    assert hashlib.sha256(w.readframes(w.getnframes())).hexdigest()==d
                prior=''
                if len(sys.argv)>2:
                    file=pathlib.Path(sys.argv[2])/f'1-{rate}-F1'/f'render-0-8-{sc}.wav'
                    with wave.open(str(file),'rb') as w:
                        assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(rate,2,3,rate*6)
                        prior=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
                checks.append(dict(rate=rate,scenario=sc,actual_pcm=d,prior_F_pcm=prior,prior_equal=(d==prior if prior else 'not checked')))
save('independent-callbacks.csv',allrows);save('prior-F-parity.csv',checks)
print(len(allrows),'callback rows',sum(x['callbacks'] for x in allrows),'callbacks',len(checks),'retained PCM,',sum(x['prior_equal']==True for x in checks),'prior F exact')
