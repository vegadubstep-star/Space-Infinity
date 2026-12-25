"""Recompute archived V profile metrics from the complete diagnostic artifact."""
import csv,hashlib,pathlib,sys,wave,zipfile
import numpy as np
archive=pathlib.Path(sys.argv[1])
assert archive.stat().st_size==125951370
assert hashlib.file_digest(archive.open('rb'),'sha256').hexdigest()=='fe723e5c99ef88455c6a0fb212dbd5d2ddd01d92875a0315e85100d839af2662'
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
root=pathlib.Path(sys.argv[2])
prior=pathlib.Path(sys.argv[3])
def read(p):
    with p.open(newline='') as f:return list(csv.DictReader(f))
ref={(int(r['rate']),int(r['scenario'])):r['V1'] for r in read(prior/'parity.csv') if r['suite']=='original'}
def keyed(name,keys):
    rows=read(root/name);out={tuple(r[k] for k in keys):r for r in rows};assert len(rows)==len(out);return out
keys=('rate','scenario','pass_number','profile_mode')
cb=keyed('callbacks.csv',keys);pg=keyed('parity.csv',keys);tg=keyed('timing-groups.csv',(*keys,'group'));sg=keyed('stage-full-groups.csv',keys)
assert (len(cb),len(pg),len(tg),len(sg))==(48,48,96,32)
total=0;counts=0;fullmiss={}
for key,row in cb.items():
    host,sc,i,mode=map(int,key)
    folder=root/f'{host}-pass{i}-mode{mode}'
    for k,v in dict(voices=16,notes=8,callbacks=2250,peak_active=24,peak_released=16,final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(row[k])==v
    f,=folder.glob(f'callback-trace-{host}-{host//375}-16-8-{sc}-0-*.csv')
    a=read(f);assert len(a)==2250 and [int(r['index']) for r in a]==list(range(2250));total+=len(a)
    full=[j for j,r in enumerate(a) if (r['active'],r['released'],r['midi_events'])==('24','16','0')];assert len(full)==2111
    with wave.open(str(folder/f'render-0-8-{sc}.wav'),'rb') as w:
        assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(host,2,3,6*host)
        assert hashlib.sha256(w.readframes(w.getnframes())).hexdigest()==pg[key]['pcm_sha256']==ref[host,sc]
    for group,indices in [('all',range(len(a))),('full_no_midi',full)]:
        w=np.array([float(a[j]['milliseconds']) for j in indices]);d=1000/375
        t=tg[(*key,group)]
        for k,v in dict(n=len(w),mean_ms=w.mean(),p50_ms=np.percentile(w,50),p95_ms=np.percentile(w,95),p99_ms=np.percentile(w,99),p999_ms=np.percentile(w,99.9),max_ms=w.max(),p999_slack_ms=d-np.percentile(w,99.9),misses=(w>d).sum(),median_raw_cycles=np.median([int(a[j]['thread_cycles']) for j in indices])).items():assert np.isclose(float(t[k]),v,rtol=1e-12,atol=1e-12),(key,k,t[k],v)
        if group=='all':assert int(t['misses'])==int(row['misses'])
        elif mode==0:fullmiss[host,sc,i]=int(t['misses'])
    if mode:
        b=read(f.with_name('stage-'+f.name));assert len(b)==len(a)
        for ar,br in zip(a,b):
            for k in ('index','active','released','midi_events','thread_cycles'):assert ar[k]==br[k]
            assert float(ar['milliseconds'])==float(br['wall_ms'])
            assert int(br['sampled_frames'])==host//375//16
        for k,v in sg[key].items():
            if k.endswith('_ns'):assert float(v)==np.median([int(b[j][k]) for j in full])
            if k.endswith('_calls'):assert int(v)==sum(int(b[j][k]) for j in full)
        for j in full:
            r=b[j];n=24*host//375//16
            assert int(r['aggregate_mirror16_route_calls'])==int(r['aggregate_pwm16_route_calls'])==n
            for k in ('noise_generate','noise_age','filter_age','gain_age','local_drive','post_vca'):assert int(r[k+'_calls'])==n
            for k in ('aggregate_prepare_nested','aggregate_tick_nested','aggregate_output_nested'):assert int(r[k+'_calls'])==(2*n if mode==4 else 0)
cov=read(root/'count-coverage.csv');assert len(cov)==104
for host in (48000,96000):
    folder=root/f'{host}-separate-count';log=(folder/'native-run.log').read_text().splitlines()
    rows=read(folder/'callbacks.csv');assert len(rows)==4
    for r in rows:
        assert (int(r['callbacks']),int(r['peak_active']),int(r['peak_released']),int(r['new_calls']),int(r['delete_calls']))==(2250,24,16,0,0);counts+=2250
    for r in cov:
        if int(r['rate'])==host:assert f"{r['category']},{r['scenario']},{r['values']}" in log
assert total==108000 and counts==18000
assert all(v==2111 for (host,sc,i),v in fullmiss.items() if host==96000)
print('Verified ZIP, 48 original exact PCM, 108000 timed callbacks, 18000 count callbacks, 96 timing groups, 32 stage groups, 104 count records.',fullmiss)
