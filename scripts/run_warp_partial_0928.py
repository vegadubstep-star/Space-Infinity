"""Scoped exact partial dependency and local-field investigation.
All compared modes have the same experimental 2ms global slew. Not release timing.
"""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
exe=[p.resolve() for p in pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts").rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
print("QA machine",platform.platform(),platform.processor(),flush=True)
out=pathlib.Path("release/native-edge-quality/warp-partial").resolve()
out.mkdir(parents=True,exist_ok=True)
def run(name,factor,mode,host=48000,stationary=False,count=False):
    folder=out/name;folder.mkdir()
    env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
    env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1",
        INFINITY_QA_WARP_CONTINUITY_SUITE="1",INFINITY_QA_WARP_PARTIAL_SUITE="1",INFINITY_QA_WARP_CONTROL_SLEW="1")
    env["INFINITY_WARP_REFERENCE_ONLY" if stationary else "INFINITY_CLEAN_WARP_SUITE"]="1"
    if factor==1:
        env.update(INFINITY_CLEAN_WARP_PROBE="1",INFINITY_CLEAN_WARP_OPT="1")
    if mode in ("D","F"):
        assert factor==1
        env["INFINITY_LEGACY_DEPENDENCIES"]="1"
    if mode=="F":env["INFINITY_QA_FINE_DEPENDENCIES"]="1"
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
    if count:
        env.update(INFINITY_QA_COUNT_WARP_CONTROL="1",INFINITY_RATE_NO_AUDIO="1")
        if factor==1:
            env.update(INFINITY_COUNT_CLEAN_WARP_PROBE="1",INFINITY_COUNT_LEGACY_DEPENDENCIES="1")
        if factor==4:env["INFINITY_COUNT_GUARDED_LEGACY_LOD"]="1"
    with (folder/"native-run.log").open("w",encoding="utf8") as log:
        result=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),str(factor)],env=env,stdout=log,stderr=subprocess.STDOUT)
    if result.returncode:
        print((folder/"native-run.log").read_text(errors="replace")[-12000:]);result.check_returncode()
    return folder
def read_rows(path):
    with path.open(newline="") as f:return list(csv.DictReader(f))
def save(name,rows):
    assert rows,name
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def db(x):return 10*math.log10(max(float(x),1e-30))
def read_wav(path):
    with wave.open(str(path),"rb") as f:
        rate=f.getframerate();n=f.getnframes();assert f.getsampwidth()==3 and f.getnchannels()==2
        pcm=f.readframes(n)
    q=np.frombuffer(pcm,dtype=np.uint8).reshape(-1,3).astype(np.int32)
    x=(q[:,0]|q[:,1]<<8|q[:,2]<<16)
    return rate,((x^0x800000)-0x800000).reshape(-1,2)/8388608.,hashlib.sha256(pcm).hexdigest()
def general(x,rate):
    rms=float(np.mean(x*x));assert rms>1e-16
    peak=float(np.max(abs(x)))
    l,r=x.T
    p=np.sum(abs(np.fft.rfft(x*np.hanning(len(x))[:,None],axis=0))**2,axis=1)
    hz=np.fft.rfftfreq(len(x),1/rate);band=(hz>=20)&(hz<=20000)
    total=float(p[band].sum());assert total>0
    bands=[(20,120),(120,500),(500,2000),(2000,8000),(8000,16000),(16000,20001)]
    m=dict(rms_dbfs=db(rms),peak_dbfs=db(peak*peak),crest_db=db(peak*peak/rms),
           mono_dbfs=db(np.mean(((l+r)*.5)**2)),stereo_corr=float(np.dot(l,r)/max(1e-30,np.dot(l,l)*np.dot(r,r))**.5),
           max_sample_step=float(np.max(abs(np.diff(x,axis=0)))),
           **{f"band_{a}_{b}_relative_db":db(p[(hz>=a)&(hz<b)].sum()/total) for a,b in bands})
    return m,p,hz,total,band
callbacks=[];metrics=[];steps=[];parity=[];coverage=[];traceGroups=[];stationaryPairs=[];criteria=[]
def cases(factor):return (44,46,47,48,49) if factor==1 else (44,46)
def latencies(folder,host,factor):
    lines=re.findall(r"QA_WARP_LATENCY,(\d+),(\d+),(\d+)",(folder/"native-run.log").read_text(errors="replace"))
    result={int(sc):int(latency) for sc,rate,latency in lines if int(rate)==host}
    assert set(result)==set(cases(factor)) and len(lines)==len(result) and min(result.values())>0
    return result
def step_stats(x,host,latency):
    block=host//375;period=block*4;notePeriod=block*(host//(block*8))
    # Compare adjacent PCM samples at the actual reported plugin delay.
    # Exclude both note-off and half-buffer note-on windows from edit groups.
    a=np.max(np.abs(np.diff(x,axis=0)),axis=1)
    sample=np.arange(1,len(x));t=sample-latency
    d=np.minimum(t%period,period-t%period)
    nd=np.minimum(t%notePeriod,notePeriod-t%notePeriod)
    ok=(t>period)&(nd>block)&(t<len(x)-period)
    rows=[]
    for group,mask in (("all",sample>0),("delayed_edit",ok&(d==0)),
        ("within_4",ok&(d<=4)),("within_24",ok&(d<=24)),("interior",ok&(d>24))):
        q=a[mask];assert len(q)>100
        rows.append(dict(group=group,n=len(q),rms=float(np.sqrt(np.mean(q*q))),p50=float(np.percentile(q,50)),
            p95=float(np.percentile(q,95)),p99=float(np.percentile(q,99)),p999=float(np.percentile(q,99.9)),max=float(q.max())))
    return rows
def collect(folder,host,factor,mode,label):
    lat=latencies(folder,host,factor);block=host//375
    rows=read_rows(folder/"callbacks.csv")
    assert len(rows)==len(cases(factor)) and {int(r["scenario"]) for r in rows}==set(cases(factor))
    for r in rows:
        sc=int(r["scenario"])
        for k,expected in dict(rate=host,block=block,voices=16,notes=8,wave=0,callbacks=2250,
            peak_active=24,peak_released=16,final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():
            assert int(r[k])==expected,(factor,host,mode,k,r)
        callbacks.append(dict(pass_id=label,factor=factor,mode=mode,latency_samples=lat[sc],**r))
        names=list(folder.glob(f"callback-trace-{host}-{block}-16-8-{sc}-0-*.csv"));assert len(names)==1
        trace=read_rows(names[0]);assert len(trace)==2250
        for group,g in (("all",trace),("full_no_midi",[t for t in trace if int(t["active"])==24 and int(t["released"])==16 and int(t["midi_events"])==0])):
            assert len(g)>=2000
            ts=np.array([float(t["milliseconds"]) for t in g]);cycles=np.array([float(t["thread_cycles"]) for t in g]);deadline=1000.*block/host
            traceGroups.append(dict(factor=factor,rate=host,mode=mode,pass_id=label,scenario=sc,group=group,n=len(g),mean_ms=float(ts.mean()),
                p50_ms=float(np.percentile(ts,50)),p95_ms=float(np.percentile(ts,95)),p99_ms=float(np.percentile(ts,99)),p999_ms=float(np.percentile(ts,99.9)),
                max_ms=float(ts.max()),p999_slack_ms=float(deadline-np.percentile(ts,99.9)),worst_slack_ms=float(deadline-ts.max()),misses=int((ts>deadline).sum()),median_raw_cycles=float(np.median(cycles))))
        rate,x,h=read_wav(folder/f"render-0-8-{sc}.wav");assert rate==host and len(x)==6*host
        m,*_=general(x,rate)
        metrics.append(dict(factor=factor,rate=host,scenario=sc,mode=mode,pass_id=label,latency_samples=lat[sc],pcm_sha256=h,**m))
        steps.extend(dict(factor=factor,rate=host,scenario=sc,mode=mode,pass_id=label,latency_samples=lat[sc],**g) for g in step_stats(x,host,lat[sc]))
def count_pass(host,mode):
    factor=1
    folder=run(f"count-{factor}-{host}-{mode}",factor,mode,host,count=True)
    latencies(folder,host,factor)
    log=(folder/"native-run.log").read_text(errors="replace")
    raw=re.findall(r"QA_WARP_CONTROL_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)",log)
    counters={int(sc):tuple(map(int,rest)) for sc,*rest in raw};assert set(counters)==set(cases(factor))
    selected=re.findall(r"CLEAN_WARP_OPT_SELECTED,(\d+)",log);assert selected==["1"]*len(cases(factor))
    warp={int(sc):tuple(map(int,vals)) for sc,*vals in re.findall(r"CLEAN_WARP_ROUTE_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+)",log)}
    local={int(sc):tuple(map(int,v)) for sc,*v in re.findall(r"QA_FINE_LOCAL_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)",log)}
    deps={int(r["scenario"]):tuple(int(r[k]) for k in ("shared_frames","local_cutoff_frames","prepared_note_visits","cutoff_cohort_hits")) for r in read_rows(folder/"legacy-dependencies-routes.csv")}
    assert set(warp)==set(deps)==set(local)==set(cases(factor))
    for sc in cases(factor):
        a,b,c,d=warp[sc];assert c>1_000_000 and d>1_000_000
        shared,cutoff,prepared,cohort=deps[sc]
        if (mode=="D" and sc==44) or (mode=="F" and sc in (44,47,48)):
            assert shared>200_000 and prepared>4_000_000 and cutoff==cohort==0,(host,mode,sc,deps[sc])
        else:assert shared==cutoff==prepared==cohort==0,(host,mode,sc,deps[sc])
        n=round(host*.002);astart,aadvance,acomplete,bstart,badvance,bcomplete=counters[sc]
        if sc!=46:
            assert astart>500 and bstart>500 and acomplete==astart and bcomplete==bstart
            assert aadvance==astart*n and badvance==bstart*n
        else:assert not any(counters[sc])
        fields=local[sc]
        expected=(True,False,False,False,False) if mode=="F" and sc==47 else (True,True,True,True,True) if mode=="F" and sc==48 else (False,)*5
        for used,n in zip(expected,fields):
            assert (1000<n<=prepared if used else n==0),(host,mode,sc,fields,prepared)
        coverage.append(dict(rate=host,mode=mode,scenario=sc,mirror_scalar=a,pwm_scalar=b,mirror_full16=c,pwm_full16=d,
            shared_frames=shared,prepared_note_visits=prepared,local_cutoff_frames=cutoff,cutoff_cohort_hits=cohort,
            local_mix_visits=fields[0],local_res_visits=fields[1],local_width_a_visits=fields[2],local_width_b_visits=fields[3],local_noise_visits=fields[4],mirror_starts=astart,mirror_advance=aadvance,mirror_complete=acomplete,
            pwm_starts=bstart,pwm_advance=badvance,pwm_complete=bcomplete))
for host in (48000,96000):
    # S-only once per rate validates independent composition of old D and S;
    # it is not a paired timing mode. D/S vs F/S are mirrored on one binary.
    sequence=("D","F","F","D","S")
    seen={}
    for mode in sequence:
        seen[mode]=seen.get(mode,0)+1;label=f"{mode}{seen[mode]}"
        p=run(f"1-{host}-{label}",1,mode,host)
        collect(p,host,1,mode,label)
    for sc in cases(1):
        rr=[r for r in metrics if r["rate"]==host and r["scenario"]==sc]
        assert len(rr)==len(sequence) and len({r["latency_samples"] for r in rr})==1
        baseline=next(r for r in rr if r["mode"]=="S")
        for r in rr:
            exact=r["pcm_sha256"]==baseline["pcm_sha256"];assert exact,(host,sc,r["mode"])
            parity.append(dict(rate=host,scenario=sc,mode=r["mode"],pass_id=r["pass_id"],exact_to_S=exact,sha256=r["pcm_sha256"]))
    for name,rows in (("callbacks.csv",callbacks),("trace-groups.csv",traceGroups),("stress-metrics.csv",metrics),("steps.csv",steps),("stress-parity.csv",parity)):save(name,rows)
    for mode in ("D","F"):count_pass(host,mode)
    for sc in cases(1):
        a,b=[r for r in coverage if r["rate"]==host and r["scenario"]==sc]
        for key in ("mirror_scalar","pwm_scalar","mirror_full16","pwm_full16","mirror_starts","mirror_advance","mirror_complete","pwm_starts","pwm_advance","pwm_complete"):
            assert a[key]==b[key],(host,sc,key,a[key],b[key])
    for name,rows in (("callbacks.csv",callbacks),("trace-groups.csv",traceGroups),("stress-metrics.csv",metrics),("steps.csv",steps),("stress-parity.csv",parity),("coverage.csv",coverage)):save(name,rows)
baseline=run("stationary-S",1,"S",stationary=True)/"warp-reference"
names=sorted(x.name for x in baseline.glob("*.wav"));assert len(names)==84
for mode in ("D","F"):
    candidate=run(f"stationary-{mode}",1,mode,stationary=True)/"warp-reference"
    assert names==sorted(x.name for x in candidate.glob("*.wav"))
    for name in names:
        r1,x1,h1=read_wav(baseline/name);r2,x2,h2=read_wav(candidate/name)
        assert r1==r2 and len(x1)==len(x2)==r1*5//4 and h1==h2,(mode,name)
        stationaryPairs.append(dict(mode=mode,file=name,rate=r1,frames=len(x1),sha256=h1,exact=True))
save("stationary-parity.csv",stationaryPairs)
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),callbacks=callbacks,
    trace_groups=traceGroups,metrics=metrics,steps=steps,coverage=coverage,
    stress_parity_records=len(parity),stationary_exact_pairs=len(stationaryPairs),limitations=[
    "Diagnostic research; no release or claim of equivalence between native and full 4x.",
    "All modes share the intentional 2ms global control slew and prior packed experimental clean saw waveform. S reference once, D old partial dependency, F adds field-level exact proof only (held packet rejected). D/F mirrored; S not paired.",
    "Case48 local mix width resonance noise; case49 additionally local sustain must fail closed. No tail, tap, envelope, waveform or rate reduction.",
    "No arbitrary automation, DAW or subjective listening proof. Original full release gates remain mandatory."
    ]),indent=2))
print("Exact partial dependency research finished, not release qualification.")
