"""Actual clean warp amount continuity and independent native dependency research.
Same binary mirrored modes; not a release test. 4x remains original full rate.
"""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
exe=[p.resolve() for p in pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts").rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/warp-continuity").resolve()
out.mkdir(parents=True,exist_ok=True)
def run(name,factor,mode,host=48000,stationary=False,count=False):
    folder=out/name;folder.mkdir()
    env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
    env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1",
        INFINITY_QA_WARP_CONTINUITY_SUITE="1")
    env["INFINITY_WARP_REFERENCE_ONLY" if stationary else "INFINITY_CLEAN_WARP_SUITE"]="1"
    if factor==1:
        env.update(INFINITY_CLEAN_WARP_PROBE="1",INFINITY_CLEAN_WARP_OPT="1")
    if mode=="D":
        assert factor==1
        env["INFINITY_LEGACY_DEPENDENCIES"]="1"
    if mode=="S":env["INFINITY_QA_WARP_CONTROL_SLEW"]="1"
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
def cases(factor):return (44,46,47) if factor==1 else (44,46)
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
def count_pass(host,factor,mode):
    folder=run(f"count-{factor}-{host}-{mode}",factor,mode,host,count=True)
    latencies(folder,host,factor)
    log=(folder/"native-run.log").read_text(errors="replace")
    raw=re.findall(r"QA_WARP_CONTROL_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)",log)
    counters={int(sc):tuple(map(int,rest)) for sc,*rest in raw};assert set(counters)==set(cases(factor)) and len(raw)==len(counters)
    if factor==1:
        selected=re.findall(r"CLEAN_WARP_OPT_SELECTED,(\d+)",log);assert selected==["1"]*len(cases(factor))
        warp={int(sc):tuple(map(int,vals)) for sc,*vals in re.findall(r"CLEAN_WARP_ROUTE_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+)",log)}
        deps={int(r["scenario"]):tuple(int(r[k]) for k in ("shared_frames","local_cutoff_frames","prepared_note_visits","cutoff_cohort_hits")) for r in read_rows(folder/"legacy-dependencies-routes.csv")}
    else:
        warp={int(r["scenario"]):(0,0,int(r["mirror"]),int(r["pwm"])) for r in read_rows(folder/"guarded-routes.csv")}
        deps={sc:(0,0,0,0) for sc in cases(factor)}
    assert set(warp)==set(cases(factor)) and set(deps)==set(cases(factor))
    for sc in cases(factor):
        a,b,c,d=warp[sc];assert c>1_000_000 and d>1_000_000
        shared,cutoff,prepared,hits=deps[sc]
        if factor==1 and mode=="D" and sc==44:assert shared>200_000 and prepared>4_000_000 and cutoff==hits==0
        else:assert shared==cutoff==prepared==hits==0,(factor,host,mode,sc,deps[sc])
        n=round(host*factor*.002)
        astart,aadvance,acomplete,bstart,badvance,bcomplete=counters[sc]
        if mode=="S" and sc!=46:
            assert astart>500 and bstart>500 and acomplete==astart and bcomplete==bstart,(factor,host,sc,counters[sc])
            assert aadvance==astart*n and badvance==bstart*n,(factor,host,sc,counters[sc],n)
        else:assert not any(counters[sc]),(factor,host,mode,sc,counters[sc])
        coverage.append(dict(factor=factor,rate=host,mode=mode,scenario=sc,mirror_scalar=a,pwm_scalar=b,mirror_full16=c,pwm_full16=d,
            shared_frames=shared,prepared_note_visits=prepared,local_cutoff_frames=cutoff,cutoff_cohort_hits=hits,
            mirror_starts=astart,mirror_advance=aadvance,mirror_complete=acomplete,pwm_starts=bstart,pwm_advance=badvance,pwm_complete=bcomplete))
for factor in (1,4):
    for host in (48000,96000):
        sequence=("C","D","S","S","D","C") if factor==1 else ("C","S","S","C")
        seen={}
        for mode in sequence:
            seen[mode]=seen.get(mode,0)+1;label=f"{mode}{seen[mode]}"
            p=run(f"{factor}-{host}-{label}",factor,mode,host)
            collect(p,host,factor,mode,label)
        for sc in cases(factor):
            rr=[r for r in metrics if r["factor"]==factor and r["rate"]==host and r["scenario"]==sc]
            assert len(rr)==len(sequence) and len({r["latency_samples"] for r in rr})==1
            for mode in set(sequence):
                assert len({r["pcm_sha256"] for r in rr if r["mode"]==mode})==1
            baseline=next(r for r in rr if r["mode"]=="C")
            for r in rr:
                exact=r["pcm_sha256"]==baseline["pcm_sha256"]
                assert exact==(r["mode"]!="S" or sc==46),(factor,host,sc,r["mode"],exact)
                parity.append(dict(factor=factor,rate=host,scenario=sc,pass_id=r["pass_id"],mode=r["mode"],exact_to_C=exact,expected_exact=r["mode"]!="S" or sc==46,sha256=r["pcm_sha256"]))
            if sc!=46:
                # Hypothesis about automation clicks, not a release/alias gate.
                # Criteria are deliberately recorded even if hypothesis fails.
                s=next(r for r in rr if r["mode"]=="S")
                def group(mode,name):
                    return next(r for r in steps if r["factor"]==factor and r["rate"]==host and r["scenario"]==sc and r["mode"]==mode and r["group"]==name)
                cEdit,sEdit=group("C","delayed_edit"),group("S","delayed_edit")
                cWin,sWin=group("C","within_24"),group("S","within_24")
                cAll,sAll=group("C","all"),group("S","all")
                cWhole,sWhole=group("C","interior"),group("S","interior")
                crit=dict(factor=factor,rate=host,scenario=sc,delayed_edit_rms_ratio=sEdit["rms"]/cEdit["rms"],delayed_edit_p99_ratio=sEdit["p99"]/cEdit["p99"],
                    near_edit_p99_ratio=sWin["p99"]/cWin["p99"],whole_max_ratio=sAll["max"]/cAll["max"],interior_p999_ratio=sWhole["p999"]/cWhole["p999"],
                    rms_delta_db=s["rms_dbfs"]-baseline["rms_dbfs"],mono_delta_db=s["mono_dbfs"]-baseline["mono_dbfs"],corr_delta=s["stereo_corr"]-baseline["stereo_corr"],
                    band8_16_delta_db=s["band_8000_16000_relative_db"]-baseline["band_8000_16000_relative_db"])
                crit["targeted_hypothesis_met"]=bool(crit["delayed_edit_rms_ratio"]<=.75 and crit["delayed_edit_p99_ratio"]<=.75 and crit["whole_max_ratio"]<=1.05
                    and crit["interior_p999_ratio"]<=1.05 and abs(crit["rms_delta_db"])<=.5 and abs(crit["mono_delta_db"])<=.5
                    and abs(crit["corr_delta"])<=.01 and abs(crit["band8_16_delta_db"])<=2.)
                criteria.append(crit)
        for mode in dict.fromkeys(sequence):count_pass(host,factor,mode)
        # Preserve all prior results even if a later rate fails.
        for name,rows in (("callbacks.csv",callbacks),("trace-groups.csv",traceGroups),("stress-metrics.csv",metrics),("steps.csv",steps),("stress-parity.csv",parity),("coverage.csv",coverage),("criteria.csv",criteria)):save(name,rows)
    baseline=run(f"stationary-{factor}-C",factor,"C",stationary=True)/"warp-reference"
    names=sorted(x.name for x in baseline.glob("*.wav"));assert len(names)==(84 if factor==1 else 168)
    for mode in (("D","S") if factor==1 else ("S",)):
        candidate=run(f"stationary-{factor}-{mode}",factor,mode,stationary=True)/"warp-reference"
        assert names==sorted(x.name for x in candidate.glob("*.wav"))
        for name in names:
            r1,x1,h1=read_wav(baseline/name);r2,x2,h2=read_wav(candidate/name)
            assert r1==r2 and len(x1)==len(x2)==r1*5//4 and h1==h2,(factor,mode,name)
            stationaryPairs.append(dict(factor=factor,mode=mode,file=name,rate=r1,frames=len(x1),sha256=h1,exact=True))
    save("stationary-parity.csv",stationaryPairs)
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),callbacks=callbacks,
    trace_groups=traceGroups,metrics=metrics,steps=steps,coverage=coverage,criteria=criteria,
    stress_parity_records=len(parity),stationary_exact_pairs=len(stationaryPairs),limitations=[
    "Diagnostic research; no release or claim of equivalence between native and full 4x.",
    "C original global amount, D independent existing dependency proof extended to native, S only 2ms global clean mirror/PWM slew. No D+S combined.",
    "Local per-note LFO/envelope and internal-rate DSP retained; no additional audio latency; global amount transition intentionally changes moving audio.",
    "Step groups aligned to reported latency; sample steps are not isolated discontinuities or subjective listening. Moving/aliased spectra and arbitrary rate/warp switches not established.",
    "Block automation, not DAW sample-accurate automation. Original full release gates remain mandatory."
    ]),indent=2))
print("Warp continuity / independent note dependency research completed, not release qualification.")
