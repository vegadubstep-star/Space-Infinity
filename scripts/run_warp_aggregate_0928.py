"""Research only: compare delayed packed F to delayed aggregate event deposition
on actual full16x2/24-note stress cases. Same extra 32-source-sample delay in
both modes; downstream DSP intentionally unchanged. NOT release qualification."""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
cases=(44,46,47,48,49);modes=("R","E","E","R")
out=pathlib.Path("release/native-edge-quality/warp-aggregate").resolve();out.mkdir(parents=True,exist_ok=True)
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
        INFINITY_LEGACY_DEPENDENCIES="1",INFINITY_QA_FINE_DEPENDENCIES="1",INFINITY_QA_WARP_AGGREGATE="1")
    if mode=="E":env["INFINITY_QA_WARP_AGGREGATE_CANDIDATE"]="1"
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
    if count:
        env.update(INFINITY_QA_COUNT_AGGREGATE="1",INFINITY_COUNT_CLEAN_WARP_PROBE="1",
            INFINITY_QA_COUNT_WARP_CONTROL="1",INFINITY_COUNT_LEGACY_DEPENDENCIES="1",INFINITY_RATE_NO_AUDIO="1")
    with (folder/"native-run.log").open("w",encoding="utf8") as log:
        proc=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"1"],env=env,stdout=log,stderr=subprocess.STDOUT)
    log=(folder/"native-run.log").read_text(errors="replace")
    if proc.returncode:print(log[-12000:]);proc.check_returncode()
    selected=re.findall(r"QA_AGGREGATE_MODE,(\d+),(\d+),(\d+)",log)
    assert len(selected)==5 and {int(sc) for sc,_,_ in selected}==set(cases)
    assert all(int(x)==(mode=="E") and int(d)==32 for _,x,d in selected)
    lat={int(sc):int(v) for sc,r,v in re.findall(r"QA_WARP_LATENCY,(\d+),(\d+),(\d+)",log) if int(r)==host}
    assert set(lat)==set(cases) and min(lat.values())>0
    print(host,label,"5 actual cases completed",flush=True)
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
    assert len(rows)==5 and {int(r["scenario"]) for r in rows}==set(cases)
    for r in rows:
        for k,v in dict(rate=host,block=host//375,voices=16,notes=8,wave=0,callbacks=2250,peak_active=24,peak_released=16,
            final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[k])==v,(folder,k,r)
    return rows
def full(data):return [r for r in data if (r["active"],r["released"],r["midi_events"])==("24","16","0")]
def boundary_steps(x,host,reported_latency):
    # Both the host/control clock and the intentionally delayed source clock
    # can affect the rendered output. Compare edit neighbourhoods on both.
    # Exclude note-on/off and release/steal neighbourhoods from edit groups.
    b=host//375;period=4*b;note_period=b*(host//(b*8))
    step=np.max(abs(np.diff(x,axis=0)),axis=1);idx=np.arange(1,len(x))
    off=idx-reported_latency
    near_note=np.minimum(off%note_period,note_period-off%note_period)
    valid=(off>period)&(off<len(x)-period)&(near_note>b)
    rows=[]
    for origin,lat in (("control_clock",reported_latency),("source_clock",reported_latency+32)):
        t=idx-lat;dist=np.minimum(t%period,period-t%period)
        for name,mask in (("at_edit",valid&(dist==0)),("within4",valid&(dist<=4)),("within24",valid&(dist<=24)),("interior",valid&(dist>24))):
            z=step[mask];assert len(z)>100,(host,origin,name,len(z))
            rows.append(dict(origin=origin,window=name,n=len(z),rms=float(np.sqrt(np.mean(z*z))),
                p95=float(np.percentile(z,95)),p99=float(np.percentile(z,99)),p999=float(np.percentile(z,99.9)),max=float(z.max())))
    return rows
callbacks=[];groups=[];pooled=[];coverage=[];metrics=[];pairs=[];missGroups=[];boundary=[]
for host in (48000,96000):
    local={};hashes={};wavdata={};latencies={}
    deadline=1000*(host//375)/host
    for p,mode in enumerate(modes):
        label=f"pass{p}-{mode}"
        folder,log,lat=run(host,mode,label)
        for r in qualify_callbacks(folder,host):
            sc=int(r["scenario"]);trace=get_trace(folder,host,sc)
            assert len(full(trace))==2111 and timing(trace,deadline)["misses"]==int(r["misses"])
            local[(p,sc)]=trace;latencies[(p,sc)]=lat[sc]
            callbacks.append(dict(pass_number=p,mode=mode,reported_plugin_latency=lat[sc],extra_source_latency=32,**r))
            for name,g in (("all",trace),("full_no_midi",full(trace))):
                groups.append(dict(rate=host,scenario=sc,pass_number=p,mode=mode,group=name,**timing(g,deadline)))
            x,h=read_wav(folder/f"render-0-8-{sc}.wav",host)
            key=(mode,sc)
            if key in hashes:assert hashes[key]==h,(host,mode,sc,h,hashes[key])
            else:hashes[key]=h;wavdata[key]=x
            metrics.append(dict(rate=host,scenario=sc,pass_number=p,mode=mode,pcm_sha256=h,**general(x,host)))
    for sc in cases:
        assert len({latencies[(p,sc)] for p in range(4)})==1
        for mode in "RE":
            allData=[r for p in range(4) if modes[p]==mode for r in local[(p,sc)]]
            for name,g in (("all",allData),("full_no_midi",full(allData))):
                pooled.append(dict(rate=host,scenario=sc,mode=mode,group=name,**timing(g,deadline)))
        # Matched callback cohorts per mirrored pair, with raw thread cycles,
        # not thread CPU time or proof about scheduler behaviour.
        for ai,bi in ((0,1),(3,2)):
            aa=local[(ai,sc)];bb=local[(bi,sc)];matched={}
            for a,b in zip(aa,bb):
                k=tuple(int(a[x]) for x in ("active","released","midi_events"))
                assert k==tuple(int(b[x]) for x in ("active","released","midi_events"))
                matched.setdefault(k,[]).append((a,b))
            for (a,r,m),dd in matched.items():
                ap=[x for x,y in dd];bp=[y for x,y in dd];at=timing(ap,deadline);bt=timing(bp,deadline)
                missGroups.append(dict(rate=host,scenario=sc,pair=f"{ai}-{bi}",active=a,released=r,midi_events=m,n=len(dd),
                    reference_misses=at["misses"],candidate_misses=bt["misses"],reference_mean_ms=at["mean_ms"],candidate_mean_ms=bt["mean_ms"],
                    reference_p999_ms=at["p999_ms"],candidate_p999_ms=bt["p999_ms"],reference_cycles=at["median_raw_cycles"],candidate_cycles=bt["median_raw_cycles"]))
        a=wavdata[("R",sc)];b=wavdata[("E",sc)];am=general(a,host);bm=general(b,host)
        assert hashes[("R",sc)]!=hashes[("E",sc)] # intended changed floating mixing and event approximation
        rel=db(np.mean((a-b)**2)/np.mean(a*a))
        late=host//2
        relLate=db(np.mean((a[late:]-b[late:])**2)/np.mean(a[late:]**2))
        amid=a.mean(axis=1);bmid=b.mean(axis=1);aside=(a[:,0]-a[:,1])*.5;bside=(b[:,0]-b[:,1])*.5
        delta={k:bm[k]-am[k] for k in am};flags=[]
        if abs(delta["rms_dbfs"])>.25:flags.append("rms")
        if abs(delta["mono_dbfs"])>.25:flags.append("mono")
        for k,v in delta.items():
            if k.startswith("band_") and abs(v)>1.:flags.append(k)
        if delta["max_step"]>.1*am["max_step"]:flags.append("max_step")
        if delta["p999_step"]>.1*am["p999_step"]:flags.append("p999_step")
        if relLate>-50:flags.append("relative_late")
        ast=boundary_steps(a,host,latencies[(0,sc)]);bst=boundary_steps(b,host,latencies[(0,sc)])
        for ar,br in zip(ast,bst):
            assert all(ar[k]==br[k] for k in ("origin","window","n"))
            if br["p999"]>1.1*ar["p999"]:flags.append(ar["origin"]+"_"+ar["window"]+"_p999")
            boundary.append(dict(rate=host,scenario=sc,origin=ar["origin"],window=ar["window"],n=ar["n"],
                **{f"ref_{k}":ar[k] for k in ("rms","p95","p99","p999","max")},**{f"candidate_{k}":br[k] for k in ("rms","p95","p99","p999","max")}))
        pairs.append(dict(rate=host,scenario=sc,relative_waveform_db=rel,relative_late_db=relLate,
            relative_mid_db=db(np.mean((amid-bmid)**2)/max(np.mean(amid**2),1e-30)),
            relative_side_db=db(np.mean((aside-bside)**2)/max(np.mean(aside**2),1e-30)),
            reference_pcm=hashes[("R",sc)],candidate_pcm=hashes[("E",sc)],
            flags=";".join(flags),**{f"delta_{k}":v for k,v in delta.items()}))
    for mode in "RE":
        folder,log,lat=run(host,mode,"count-"+mode,count=True)
        qualify_callbacks(folder,host)
        # The original clean warp dispatcher must not execute any scalar or
        # standard vector fallback once either delayed arm is selected.
        routes=re.findall(r"CLEAN_WARP_ROUTE_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+)",log)
        assert len(routes)==5 and {int(x[0]) for x in routes}==set(cases) and all(not any(map(int,r[1:])) for r in routes)
        records=re.findall(r"QA_AGGREGATE_COUNTS,([\d,]+)",log)
        assert len(records)==10
        for line in records:
            sc,o,n,starts,steals,retire,startup,phase,wraps,splits,backs=map(int,line.split(","))
            assert sc in cases and o in (0,1)
            assert n==6769664*(host//48000) and starts>24 and starts==steals+retire+24 and startup==starts*32 and phase==n-starts
            assert (wraps>0 and splits>0 and 0<=backs<=splits) if mode=="E" else wraps==splits==backs==0
            coverage.append(dict(rate=host,mode=mode,scenario=sc,oscillator=o,full16_calls=n,starts=starts,steals=steals,retirements=retire,
                startup_samples=startup,phase_checks=phase,wraps=wraps,splits=splits,backwards=backs))
        localFields={int(sc):tuple(map(int,v)) for sc,*v in re.findall(r"QA_FINE_LOCAL_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)",log)}
        deps={int(r["scenario"]):tuple(int(r[k]) for k in ("shared_frames","local_cutoff_frames","prepared_note_visits","cutoff_cohort_hits")) for r in read(folder/"legacy-dependencies-routes.csv")}
        assert set(deps)==set(localFields)==set(cases)
        for sc in cases:
            expected=6769664*(host//48000)
            assert deps[sc]==((host*6,0,expected,0) if sc in (44,47,48) else (0,0,0,0))
            assert all((v>1000) if enable else v==0 for v,enable in zip(localFields[sc],(True,False,False,False,False) if sc==47 else (True,)*5 if sc==48 else (False,)*5))
    for sc in cases:
        for o in (0,1):
            a,b=[r for r in coverage if r["rate"]==host and r["scenario"]==sc and r["oscillator"]==o]
            for k in ("full16_calls","starts","steals","retirements","startup_samples","phase_checks"):assert a[k]==b[k],(host,sc,o,k,a,b)
    for name,rows in (("callbacks.csv",callbacks),("trace-groups.csv",groups),("pooled.csv",pooled),("coverage.csv",coverage),("metrics.csv",metrics),("paired-quality.csv",pairs),("matched-groups.csv",missGroups),("boundary-steps.csv",boundary)):save(name,rows)
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),callbacks=callbacks,groups=groups,
    pooled=pooled,coverage=coverage,metrics=metrics,paired_quality=pairs,matched_groups=missGroups,boundary_steps=boundary,limitations=[
    "CI-only native F research; normal full4x production and ordinary release gates untouched.",
    "Both arms add an explicit 32 host-sample delay only to each warp source; original envelopes, filter, other sources and host-reported latency remain unchanged. Neither arm is a release candidate.",
    "At slot retirement or steal, both delayed arms reset pending source history, on the existing processor note lifetime. Full original release times/taps remain, but the extra 32-sample latency has not been integrated into actual lifecycle semantics.",
    "Candidate event deposition uses piecewise-linear amount and phase within each observed sample. Source onset uses bounded periodic prehistory extrapolated from first rate and amount. No arbitrary motion, true alias decomposition, listening or DAW proof.",
    "Non-bit-exact relative output metrics are comparisons against same-delay frozen packed research, not ground truth or an audible equivalence gate. Structural success is not release readiness.",
    "Raw thread cycles and measured wall times are not actual per-thread CPU or scheduler evidence. Separate count passes are excluded from timing."
    ]),indent=2))
print("Scoped aggregate source experiment completed; inspect actual measured CPU and quality before any further integration.")
