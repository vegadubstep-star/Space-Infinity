import pathlib, re, csv, hashlib, wave, math, numpy as np, json, sys
base=pathlib.Path(sys.argv[1]) # path to extracted artifact native-edge-quality/warp-amp-dependencies
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
# Reuse original verified analysis methods, never execute a native command here.
original=(pathlib.Path(__file__).resolve().parent/'previous-runner.py').read_text()
cases=(44,46,47,48,49,50,51,52);modes=('E','G','G','E')
exec(original[original.index('def read(p):'):original.index('def run(host,mode,label,count=False):')])
exec(original[original.index('def db(x):'):original.index('callbacks=[];')])
host=48000;deadline=1000*128/host
callbacks=[];groups=[];pooled=[];coverage=[];metrics=[];parity=[];missGroups=[];fieldCounts=[];local={};hashes={}
for p,mode in enumerate(modes):
    folder=base/f'48000-pass{p}-{mode}'
    for r in qualify_callbacks(folder,host):
        sc=int(r['scenario']);trace=get_trace(folder,host,sc)
        assert len(full(trace))==2111 and timing(trace,deadline)['misses']==int(r['misses'])
        local[(p,sc)]=trace
        callbacks.append(dict(pass_number=p,mode=mode,**r))
        for name,g in (('all',trace),('full_no_midi',full(trace))):groups.append(dict(rate=host,scenario=sc,pass_number=p,mode=mode,group=name,**timing(g,deadline)))
        x,h=read_wav(folder/f'render-0-8-{sc}.wav',host);hashes[(p,sc)]=h
        metrics.append(dict(rate=host,scenario=sc,pass_number=p,mode=mode,pcm_sha256=h,**general(x,host)))
for sc in cases:
    assert len({hashes[(p,sc)] for p in range(4)})==1
    parity.append(dict(rate=host,scenario=sc,exact=True,**{f'pass{p}_{modes[p]}':hashes[(p,sc)] for p in range(4)}))
    for mode in 'EG':
        allData=[r for p in range(4) if modes[p]==mode for r in local[(p,sc)]]
        for name,g in (('all',allData),('full_no_midi',full(allData))):pooled.append(dict(rate=host,scenario=sc,mode=mode,group=name,**timing(g,deadline)))
    for ai,bi in ((0,1),(3,2)):
        matched={}
        for a,b in zip(local[(ai,sc)],local[(bi,sc)]):
            k=tuple(int(a[x]) for x in ('active','released','midi_events'));assert k==tuple(int(b[x]) for x in ('active','released','midi_events'))
            matched.setdefault(k,[]).append((a,b))
        for (a,r,m),dd in matched.items():
            at=timing([x for x,y in dd],deadline);bt=timing([y for x,y in dd],deadline)
            missGroups.append(dict(rate=host,scenario=sc,pair=f'{ai}-{bi}',active=a,released=r,midi_events=m,n=len(dd),reference_misses=at['misses'],candidate_misses=bt['misses'],reference_mean_ms=at['mean_ms'],candidate_mean_ms=bt['mean_ms'],reference_p999_ms=at['p999_ms'],candidate_p999_ms=bt['p999_ms'],reference_cycles=at['median_raw_cycles'],candidate_cycles=bt['median_raw_cycles']))
for mode in 'EG':
    folder=base/f'48000-count-{mode}';qualify_callbacks(folder,host);log=(folder/'native-run.log').read_text()
    records=re.findall(r'QA_AGGREGATE_COUNTS,([\d,]+)',log)
    assert len(records)==2*len(cases)
    for line in records:
        sc,o,n,starts,steals,retire,startup,phase,wraps,splits,backs=map(int,line.split(','))
        assert n==6769664 and starts>24 and starts==steals+retire+24 and startup==starts*32 and phase==n-starts
        coverage.append(dict(rate=host,mode=mode,scenario=sc,oscillator=o,full16_calls=n,starts=starts,steals=steals,retirements=retire,startup_samples=startup,phase_checks=phase,wraps=wraps,splits=splits,backwards=backs))
    fine={int(sc):tuple(map(int,v)) for sc,*v in re.findall(r'QA_FINE_LOCAL_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)',log)}
    amp={int(sc):tuple(map(int,v)) for sc,*v in re.findall(r'QA_AMP_LOCAL_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)',log)}
    deps={int(r['scenario']):tuple(int(r[k]) for k in ('shared_frames','local_cutoff_frames','prepared_note_visits','cutoff_cohort_hits')) for r in read(folder/'legacy-dependencies-routes.csv')}
    assert set(deps)==set(fine)==set(amp)==set(cases)
    for sc in cases:
        fieldCounts.append(dict(rate=host,mode=mode,scenario=sc,shared_frames=deps[sc][0],prepared_note_visits=deps[sc][2],**dict(zip(('mix','resonance','widthA','widthB','noise'),fine[sc])),**dict(zip(('sustain','decay','release','prepared_decay','prepared_curved_release','prepared_tail_release'),amp[sc]))))
for sc in cases:
    for o in (0,1):
        a,b=[r for r in coverage if r['scenario']==sc and r['oscillator']==o]
        assert all(a[k]==b[k] for k in a if k!='mode')
for name,rows in [('callbacks.csv',callbacks),('trace-groups.csv',groups),('pooled.csv',pooled),('coverage.csv',coverage),('metrics.csv',metrics),('parity.csv',parity),('matched-groups.csv',missGroups),('field-counts.csv',fieldCounts)]:save(name,rows)
assert read(base/'parity.csv')==read(out/'parity.csv')
for sc in cases:
    a,b=[r for r in pooled if r['scenario']==sc and r['group']=='all']
    print(sc,round(a['mean_ms'],5),round(b['mean_ms'],5),round(a['p999_ms'],5),round(b['p999_ms'],5),a['misses'],b['misses'])
for mode in 'EG':
    r=[r for r in pooled if r['mode']==mode and r['group']=='all'];f=[r for r in pooled if r['mode']==mode and r['group']=='full_no_midi']
    print(mode,'mean',np.mean([x['mean_ms'] for x in r]),'misses',sum(x['misses'] for x in r),'full misses',sum(x['misses'] for x in f),'max',max(x['max_ms'] for x in r))
print('rows',*[len(x) for x in (callbacks,groups,pooled,coverage,metrics,parity,missGroups,fieldCounts)])
