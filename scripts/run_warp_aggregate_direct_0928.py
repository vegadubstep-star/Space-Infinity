"""Research only: G/H/I exact source routing/phase and stage-consumed amp duration. Same aggregate event source and source-only delay."""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
cases=(44,46,47,48,49,50,51,52,53);modes=("G","H","I","I","H","G")
out=pathlib.Path("release/native-edge-quality/warp-aggregate-direct").resolve();out.mkdir(parents=True,exist_ok=True)
exe=[p.resolve() for p in pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts").rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
print("QA machine",platform.platform(),platform.processor(),flush=True)
def read(p):
    with p.open(newline="") as f:return list(csv.DictReader(f))
def save(name,rows):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def run(host,mode,label,count=False):
    folder=out/f"{host}-{label}";folder.mkdir()
    env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
    env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1",
        INFINITY_QA_WARP_CONTINUITY_SUITE="1",INFINITY_QA_WARP_PARTIAL_SUITE="1",INFINITY_QA_WARP_CONTROL_SLEW="1",
        INFINITY_CLEAN_WARP_SUITE="1",INFINITY_CLEAN_WARP_PROBE="1",INFINITY_CLEAN_WARP_OPT="1",
        INFINITY_LEGACY_DEPENDENCIES="1",INFINITY_QA_FINE_DEPENDENCIES="1",INFINITY_QA_WARP_AGGREGATE="1",
        INFINITY_QA_WARP_AGGREGATE_CANDIDATE="1",INFINITY_QA_AMP_SUITE="1")
    env["INFINITY_QA_AMP_DEPENDENCIES"]="1"
    if mode in ("H","I"):env["INFINITY_QA_AGGREGATE_DIRECT"]="1"
    if mode=="I":env["INFINITY_QA_DEMAND_AMP"]="1"
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
    if count:
        env.update(INFINITY_QA_COUNT_AGGREGATE="1",INFINITY_COUNT_CLEAN_WARP_PROBE="1",
            INFINITY_QA_COUNT_WARP_CONTROL="1",INFINITY_COUNT_LEGACY_DEPENDENCIES="1",INFINITY_RATE_NO_AUDIO="1")
    with (folder/"native-run.log").open("w",encoding="utf8") as log:
        proc=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"1"],env=env,stdout=log,stderr=subprocess.STDOUT)
    log=(folder/"native-run.log").read_text(errors="replace")
    if proc.returncode:print(log[-12000:]);proc.check_returncode()
    selected=re.findall(r"QA_AGGREGATE_MODE,(\d+),(\d+),(\d+)",log)
    assert len(selected)==len(cases) and {int(sc) for sc,_,_ in selected}==set(cases)
    assert all(int(x)==1 and int(d)==32 for _,x,d in selected)
    amp=re.findall(r"QA_AMP_DEPENDENCIES,(\d+),(\d+)",log)
    assert len(amp)==len(cases) and {int(sc) for sc,_ in amp}==set(cases)
    assert all(int(x)==1 for _,x in amp)
    direct=re.findall(r"QA_AGG_DIRECT_DEMAND,(\d+),(\d+),(\d+)",log)
    assert len(direct)==len(cases) and {int(sc) for sc,_,_ in direct}==set(cases)
    assert all(int(a)==(mode!="G") and int(b)==(mode=="I") for _,a,b in direct)
    lat={int(sc):int(v) for sc,r,v in re.findall(r"QA_WARP_LATENCY,(\d+),(\d+),(\d+)",log) if int(r)==host}
    assert set(lat)==set(cases) and set(lat.values())=={109 if host==48000 else 157}
    print(host,label,len(cases),"actual cases completed",flush=True)
    return folder,log,lat
def db(x):return 10*math.log10(max(float(x),1e-30))
def read_wav(path,host):
    with wave.open(str(path),"rb") as f:
        assert (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())==(host,2,3,host*6)
        pcm=f.readframes(f.getnframes())
    q=np.frombuffer(pcm,dtype=np.uint8).reshape(-1,3).astype(np.int32);x=q[:,0]|q[:,1]<<8|q[:,2]<<16
    return ((x^0x800000)-0x800000).reshape(-1,2)/8388608.,hashlib.sha256(pcm).hexdigest()
def general(x,rate):
    rms=float(np.mean(x*x));assert rms>1e-16
    l,r=x.T;peak=float(np.max(abs(x)));step=np.max(abs(np.diff(x,axis=0)),axis=1)
    p=np.sum(abs(np.fft.rfft(x*np.hanning(len(x))[:,None],axis=0))**2,axis=1)
    hz=np.fft.rfftfreq(len(x),1/rate);band=(hz>=20)&(hz<=20000)
    total=float(p[band].sum());assert total>0
    bands=[(20,120),(120,500),(500,2000),(2000,8000),(8000,16000),(16000,20001)]
    return dict(rms_dbfs=db(rms),peak_dbfs=db(peak*peak),crest_db=db(peak*peak/rms),mono_dbfs=db(np.mean(((l+r)*.5)**2)),
            stereo_corr=float(np.dot(l,r)/max(1e-30,np.dot(l,l)*np.dot(r,r))**.5),
            max_step=float(step.max()),p999_step=float(np.percentile(step,99.9)),
            **{f"band_{a}_{b}_relative_db":db(p[(hz>=a)&(hz<b)].sum()/total) for a,b in bands})
def timing(data,deadline):
    x=np.array([float(t["milliseconds"]) for t in data]);c=np.array([int(t["thread_cycles"]) for t in data])
    assert len(x)>0
    return dict(n=len(x),mean_ms=float(x.mean()),p50_ms=float(np.percentile(x,50)),p95_ms=float(np.percentile(x,95)),p99_ms=float(np.percentile(x,99)),
        p999_ms=float(np.percentile(x,99.9)),max_ms=float(x.max()),p999_slack_ms=float(deadline-np.percentile(x,99.9)),
        worst_slack_ms=float(deadline-x.max()),misses=int((x>deadline).sum()),median_raw_cycles=float(np.median(c)))
def get_trace(folder,host,sc):
    block=host//375
    f,=folder.glob(f"callback-trace-{host}-{block}-16-8-{sc}-0-*.csv")
    rows=read(f);assert len(rows)==2250 and [int(r["index"]) for r in rows]==list(range(2250))
    return rows
def qualify_callbacks(folder,host):
    rows=read(folder/"callbacks.csv")
    assert len(rows)==len(cases) and {int(r["scenario"]) for r in rows}==set(cases)
    for r in rows:
        for k,v in dict(rate=host,block=host//375,voices=16,notes=8,wave=0,callbacks=2250,peak_active=24,peak_released=16,
            final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[k])==v,(folder,k,r)
    return rows
def full(data):return [r for r in data if (r["active"],r["released"],r["midi_events"])==("24","16","0")]
callbacks=[];groups=[];pooled=[];coverage=[];metrics=[];parity=[];missGroups=[];fieldCounts=[]
reference={(int(r["rate"]),int(r["scenario"])):r["sha256"] for r in read(pathlib.Path("docs/warp-aggregate-stage-51720363433/retained-wav-check.csv"))}
assert len(reference)==18
for host in (48000,96000):
    local={};hashes={};latencies={}
    deadline=1000*(host//375)/host
    for p,mode in enumerate(modes):
        folder,log,lat=run(host,mode,f"pass{p}-{mode}")
        for r in qualify_callbacks(folder,host):
            sc=int(r["scenario"]);trace=get_trace(folder,host,sc)
            assert len(full(trace))==2111 and timing(trace,deadline)["misses"]==int(r["misses"])
            local[(p,sc)]=trace;latencies[(p,sc)]=lat[sc]
            callbacks.append(dict(pass_number=p,mode=mode,reported_plugin_latency=lat[sc],extra_source_latency=32,**r))
            for name,g in (("all",trace),("full_no_midi",full(trace))):
                groups.append(dict(rate=host,scenario=sc,pass_number=p,mode=mode,group=name,**timing(g,deadline)))
            x,h=read_wav(folder/f"render-0-8-{sc}.wav",host)
            hashes[(p,sc)]=h
            metrics.append(dict(rate=host,scenario=sc,pass_number=p,mode=mode,pcm_sha256=h,**general(x,host)))
    for sc in cases:
        assert len({latencies[(p,sc)] for p in range(6)})==1
        # Mandatory exact same-format PCM for all six actual full overlap renders.
        exact={hashes[(p,sc)] for p in range(6)}=={reference[(host,sc)]}
        parity.append(dict(rate=host,scenario=sc,exact=exact,**{f"pass{p}_{modes[p]}":hashes[(p,sc)] for p in range(6)}))
        for mode in "GHI":
            allData=[r for p in range(6) if modes[p]==mode for r in local[(p,sc)]]
            for name,g in (("all",allData),("full_no_midi",full(allData))):
                pooled.append(dict(rate=host,scenario=sc,mode=mode,group=name,**timing(g,deadline)))
        for ai,bi in ((0,1),(5,4),(1,2),(4,3),(0,2),(5,3)):
            matched={}
            for a,b in zip(local[(ai,sc)],local[(bi,sc)]):
                k=tuple(int(a[x]) for x in ("active","released","midi_events"))
                assert k==tuple(int(b[x]) for x in ("active","released","midi_events"))
                matched.setdefault(k,[]).append((a,b))
            for (a,r,m),dd in matched.items():
                at=timing([x for x,y in dd],deadline);bt=timing([y for x,y in dd],deadline)
                missGroups.append(dict(rate=host,scenario=sc,pair=f"{ai}-{bi}",comparison=modes[ai]+modes[bi],active=a,released=r,midi_events=m,n=len(dd),
                    reference_misses=at["misses"],candidate_misses=bt["misses"],reference_mean_ms=at["mean_ms"],candidate_mean_ms=bt["mean_ms"],
                    reference_p999_ms=at["p999_ms"],candidate_p999_ms=bt["p999_ms"],reference_cycles=at["median_raw_cycles"],candidate_cycles=bt["median_raw_cycles"]))
    for name,rows in (("callbacks.csv",callbacks),("trace-groups.csv",groups),("pooled.csv",pooled),("metrics.csv",metrics),("parity.csv",parity),("matched-groups.csv",missGroups)):save(name,rows)
    assert all(r["exact"] for r in parity),parity
    # 50/51 are genuinely different from saturated case49, and active duration routes change 51 relative to50.
    assert len({hashes[(0,sc)] for sc in (49,50,51,52,53)})==5
    for mode in "GHI":
        folder,log,lat=run(host,mode,"count-"+mode,count=True)
        qualify_callbacks(folder,host)
        routes=re.findall(r"CLEAN_WARP_ROUTE_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+)",log)
        assert len(routes)==len(cases) and {int(x[0]) for x in routes}==set(cases) and all(not any(map(int,r[1:])) for r in routes)
        records=re.findall(r"QA_AGGREGATE_COUNTS,([\d,]+)",log)
        assert len(records)==2*len(cases)
        for line in records:
            sc,o,n,starts,steals,retire,startup,phase,wraps,splits,backs=map(int,line.split(","))
            assert sc in cases and o in (0,1)
            assert n==6769664*(host//48000) and starts>24 and starts==steals+retire+24 and startup==starts*32 and phase==n-starts
            assert wraps>0 and splits>0 and 0<=backs<=splits
            coverage.append(dict(rate=host,mode=mode,scenario=sc,oscillator=o,full16_calls=n,starts=starts,steals=steals,retirements=retire,
                startup_samples=startup,phase_checks=phase,wraps=wraps,splits=splits,backwards=backs))
        fine={int(sc):tuple(map(int,v)) for sc,*v in re.findall(r"QA_FINE_LOCAL_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)",log)}
        amp={int(sc):tuple(map(int,v)) for sc,*v in re.findall(r"QA_AMP_LOCAL_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)",log)}
        demand={int(sc):tuple(map(int,v)) for sc,*v in re.findall(r"QA_AMP_DEMAND_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+)",log)}
        assert set(demand)==set(cases)
        deps={int(r["scenario"]):tuple(int(r[k]) for k in ("shared_frames","local_cutoff_frames","prepared_note_visits","cutoff_cohort_hits")) for r in read(folder/"legacy-dependencies-routes.csv")}
        assert set(deps)==set(fine)==set(amp)==set(cases)
        for sc in cases:
            expected=6769664*(host//48000)
            proof=sc in (44,47,48,49,50,51,53)
            assert deps[sc]==((host*6,0,expected,0) if proof else (0,0,0,0)),(host,mode,sc,deps[sc])
            wanted=(True,False,False,False,False) if sc==47 else (True,)*5 if proof and sc>=48 else (False,)*5
            assert all((v>1000) if enable else v==0 for v,enable in zip(fine[sc],wanted)),(host,mode,sc,fine[sc])
            v=amp[sc]
            if sc==50:assert v[0]>1000 and not any(v[1:]),v
            elif sc==51:assert min(v[:4])>1000 and v[4]==0 and v[5]>1000,v
            elif sc==53:assert min(v[:5])>1000 and v[5]==0,v
            elif sc==49:assert not any(v[1:]),v # saturated old fixture need not differ
            else:assert not any(v),v
            q=demand[sc]
            if mode=="I" and sc in (51,53):
                assert q[0]==v[3] and q[2]==v[4]+v[5] and sum(q[:2])==sum(q[2:])==expected,(host,sc,q,v,expected)
                assert q[1]>1000 and q[3]>1000
            else:assert not any(q),(host,mode,sc,q)
            fieldCounts.append(dict(rate=host,mode=mode,scenario=sc,shared_frames=deps[sc][0],prepared_note_visits=deps[sc][2],
                **dict(zip(("used_decay","omitted_decay","used_release","omitted_release"),q)),
                **dict(zip(("mix","resonance","widthA","widthB","noise"),fine[sc])),
                **dict(zip(("sustain","decay","release","prepared_decay","prepared_curved_release","prepared_tail_release"),v))))
    for sc in cases:
        for o in (0,1):
            a,b,c=[r for r in coverage if r["rate"]==host and r["scenario"]==sc and r["oscillator"]==o]
            assert all(a[k]==b[k]==c[k] for k in a if k!="mode"),(host,sc,o,a,b,c)
        a,b,c=[r for r in fieldCounts if r["rate"]==host and r["scenario"]==sc]
        assert all(a[k]==b[k] for k in a if k!="mode"),(host,sc,a,b)
        assert all(a[k]==c[k] for k in ("shared_frames","prepared_note_visits","mix","resonance","widthA","widthB","noise","sustain","prepared_decay","prepared_curved_release","prepared_tail_release")),(host,sc,a,c)
    for name,rows in (("callbacks.csv",callbacks),("trace-groups.csv",groups),("pooled.csv",pooled),("coverage.csv",coverage),("metrics.csv",metrics),("parity.csv",parity),("matched-groups.csv",missGroups),("field-counts.csv",fieldCounts)):save(name,rows)
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),callbacks=callbacks,groups=groups,
    pooled=pooled,coverage=coverage,metrics=metrics,parity=parity,matched_groups=missGroups,field_counts=fieldCounts,limitations=[
    "All arms use the same delayed aggregate event G research source. Extra 32 host samples remain source-only and are not integrated into host latency, global controls or actual voice lifecycle.",
    "Full16x2 and original release semantics required. Same-format exact PCM is mandatory within the same host rate and case; not production equivalence.",
    "Case51 requires actual prepared decay and musical-tail release; case53 independently requires actual curved decay and curved release. Unknown route target5 in case52 retains original fallback. Ordinary 4x production and full release gates untouched.",
    "No actual thread CPU or scheduler proof, DAW playback, listening proof, or comprehensive FM/scan/nonlinear equivalence. Count passes excluded from timing."
    ]),indent=2))
assert len(callbacks)==108 and len(parity)==18 and len(coverage)==108 and len(fieldCounts)==54
print("G/H/I direct phase/routing and stage-demand proof finished; not a release qualification.")
