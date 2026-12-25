"""Actual CI-only whole-output delay vs source-only delay, and full-rate references."""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
cases=(46,44,51,52,53,54,55,56,57); modes=("B","J","J","B")
out=pathlib.Path("release/native-edge-quality/warp-lifecycle-reference").resolve();out.mkdir(parents=True,exist_ok=True)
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
        INFINITY_QA_WARP_CONTINUITY_SUITE="1",INFINITY_CLEAN_WARP_SUITE="1",INFINITY_QA_LIFECYCLE_REFERENCE="1")
    if mode!="R":env["INFINITY_QA_WARP_CONTROL_SLEW"]="1"
    if mode in "BJP":env.update(INFINITY_CLEAN_WARP_PROBE="1",INFINITY_CLEAN_WARP_OPT="1",
        INFINITY_LEGACY_DEPENDENCIES="1",INFINITY_QA_FINE_DEPENDENCIES="1")
    if mode in "JP":env.update(INFINITY_QA_WARP_AGGREGATE="1",INFINITY_QA_AMP_DEPENDENCIES="1")
    if mode=="J":env.update(INFINITY_QA_WARP_AGGREGATE_CANDIDATE="1",INFINITY_QA_AGGREGATE_DIRECT="1",
        INFINITY_QA_DEMAND_AMP="1",INFINITY_QA_DRIVE_DEPENDENCY="1")
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
    if count:env.update(INFINITY_QA_COUNT_AGGREGATE="1",INFINITY_COUNT_CLEAN_WARP_PROBE="1",
        INFINITY_QA_COUNT_WARP_CONTROL="1",INFINITY_COUNT_LEGACY_DEPENDENCIES="1",INFINITY_RATE_NO_AUDIO="1")
    with (folder/"native-run.log").open("w",encoding="utf8") as log:
        proc=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"4" if mode in "RS" else "1"],env=env,stdout=log,stderr=subprocess.STDOUT)
    log=(folder/"native-run.log").read_text(errors="replace")
    if proc.returncode:print(log[-12000:]);proc.check_returncode()
    selected=re.findall(r"QA_AGGREGATE_MODE,(\d+),(\d+),(\d+)",log)
    if mode in "JP":
        assert len(selected)==len(cases) and {int(sc) for sc,_,_ in selected}==set(cases)
        assert all(int(x)==(mode=="J") and int(d)==32 for _,x,d in selected)
    else:assert not selected
    direct=re.findall(r"QA_AGG_DIRECT_DEMAND,(\d+),(\d+),(\d+)",log)
    assert len(direct)==len(cases) and all(int(a)==int(b)==(mode=="J") for _,a,b in direct)
    drive=re.findall(r"QA_DRIVE_DEPENDENCY,(\d+),(\d+)",log)
    assert len(drive)==len(cases) and all(int(v)==(mode=="J") for _,v in drive)
    lat={int(sc):int(v) for sc,r,v in re.findall(r"QA_WARP_LATENCY,(\d+),(\d+),(\d+)",log) if int(r)==host}
    assert set(lat)==set(cases) and set(lat.values())=={(115 if host==48000 else 163) if mode in "RS" else (109 if host==48000 else 157)}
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
        for k,v in dict(rate=host,block=host//375,voices=16,notes=8,wave=0,callbacks=2250,peak_active=24,
            new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[k])==v,(folder,k,r)
        sc=int(r["scenario"])
        assert (int(r["peak_released"])==16 if sc<56 else 16<=int(r["peak_released"])<=24),(folder,sc,r)
        assert (int(r["final_active"]),int(r["final_released"]))==((0,0) if sc>=56 else (24,16)),(folder,sc,r)
    return rows
def full(data):return [r for r in data if (r["active"],r["released"],r["midi_events"])==("24","16","0")]
def diff(a,b):
    assert a.shape==b.shape and len(a)
    d=a-b; base=np.mean(b*b);err=np.mean(d*d)
    return dict(relative_error_db=db(err/max(base,1e-30)),reference_rms_dbfs=db(base),candidate_rms_dbfs=db(np.mean(a*a)),
        rms_delta_db=db(np.mean(a*a)/max(base,1e-30)),max_abs_difference=float(np.max(abs(d))),
        candidate_peak=float(np.max(abs(a))),reference_peak=float(np.max(abs(b))),
        candidate_max_step=float(np.max(abs(np.diff(a,axis=0)))),reference_max_step=float(np.max(abs(np.diff(b,axis=0)))))
def aligned(x,offset,n):return x[offset:offset+n]
callbacks=[];groups=[];pooled=[];metrics=[];parity=[];windows=[];comparisons=[];coverage=[];eventWindows=[];cohorts=[]
reference={(int(r["rate"]),int(r["scenario"])):r["expected"] for r in read(pathlib.Path("docs/warp-drive-dependency-51735321272/parity.csv"))}
assert len(reference)==14
for host in (48000,96000):
    local={};hashes={};latencies={};audio={};deadline=1000/375;block=host//375
    labels=[(f"pass{p}-{m}",m) for p,m in enumerate(modes)]+[("reference-P","P"),("reference-R","R"),("reference-S","S")]
    for label,mode in labels:
        folder,log,lat=run(host,mode,label)
        for r in qualify_callbacks(folder,host):
            sc=int(r["scenario"]);trace=get_trace(folder,host,sc)
            assert (len(full(trace))==2111 if sc<56 else 100<len(full(trace))<2111) and timing(trace,deadline)["misses"]==int(r["misses"])
            local[(label,sc)]=trace;latencies[(label,sc)]=lat[sc]
            callbacks.append(dict(label=label,mode=mode,reported_plugin_latency=lat[sc],extra_source_latency=32 if mode in "JP" else 0,**r))
            for groupName,g in (("all",trace),("full_no_midi",full(trace))):
                groups.append(dict(rate=host,scenario=sc,label=label,mode=mode,group=groupName,**timing(g,deadline)))
            x,h=read_wav(folder/f"render-0-8-{sc}.wav",host);hashes[(label,sc)]=h
            metrics.append(dict(rate=host,scenario=sc,label=label,mode=mode,pcm_sha256=h,**general(x,host)))
            # Keep one actual render per mode for comparisons. Exact repeated WAVs mandatory.
            audio.setdefault((mode,sc),x)
    for sc in cases:
        for mode,indices in (("B",(0,3)),("J",(1,2))):
            ls=[f"pass{i}-{mode}" for i in indices]
            expected=reference.get((host,sc)) if mode=="J" else None
            exact=hashes[(ls[0],sc)]==hashes[(ls[1],sc)]
            if expected:exact=exact and hashes[(ls[0],sc)]==expected
            parity.append(dict(rate=host,scenario=sc,mode=mode,exact=exact,prior_reference=bool(expected),first=hashes[(ls[0],sc)],second=hashes[(ls[1],sc)],expected=expected or ""))
            assert exact,parity[-1]
            t=[r for l in ls for r in local[l,sc]]
            for name,g in (("all",t),("full_no_midi",full(t))):
                pooled.append(dict(rate=host,scenario=sc,mode=mode,group=name,**timing(g,deadline)))
        for ai,bi in ((0,1),(3,2)):
            matched={}
            for a,b in zip(local[f"pass{ai}-B",sc],local[f"pass{bi}-J",sc]):
                ka=tuple(int(a[k]) for k in ("active","released","midi_events"))
                kb=tuple(int(b[k]) for k in ("active","released","midi_events"))
                # Different waveforms may change lifecycle; never merge
                # unlike cohorts. Record both states, even if different.
                matched.setdefault((*ka,*kb),[]).append((a,b))
            for (aa,ar,am,ba,br,bm),g in matched.items():
                at=timing([a for a,b in g],deadline);bt=timing([b for a,b in g],deadline)
                cohorts.append(dict(rate=host,scenario=sc,pair=f"{ai}-{bi}",B_active=aa,B_released=ar,B_midi=am,
                    J_active=ba,J_released=br,J_midi=bm,n=len(g),B_misses=at["misses"],J_misses=bt["misses"],
                    B_mean_ms=at["mean_ms"],J_mean_ms=bt["mean_ms"],B_p999_ms=at["p999_ms"],J_p999_ms=bt["p999_ms"],
                    B_median_raw_cycles=at["median_raw_cycles"],J_median_raw_cycles=bt["median_raw_cycles"]))
        for mode in "PRS":
            t=local[f"reference-{mode}",sc]
            for name,g in (("all",t),("full_no_midi",full(t))):
                pooled.append(dict(rate=host,scenario=sc,mode=mode,group=name,**timing(g,deadline)))
        # Fixed predeclared latency offsets only. J/P extra delay is source-only,
        # not a valid compensating host latency. Compare both reported & +32.
        hostlat={"B":latencies["pass0-B",sc],"J":latencies["pass1-J",sc],"P":latencies["reference-P",sc],
                 "R":latencies["reference-R",sc],"S":latencies["reference-S",sc]}
        # Explicit event time axis: use actual callback MIDI counts; chord replacement
        # occurs at block start / midpoint. Initial onset, final note-off, silence separate.
        trace=local["pass1-J",sc]
        events=[(int(r["index"])*block,int(r["midi_events"])) for r in trace if int(r["midi_events"])]
        assert events[0]==(0,8)
        if sc>=56:assert events[-1]==(host*3,8)
        for a,b,extra in (("J","B",0),("J","B",32),("P","B",32),("J","P",32),("J","R",32),("J","S",32),("S","R",0),("B","S",0)):
            oa=hostlat[a]+(extra if a in "JP" else 0);ob=hostlat[b]+(32 if b=="P" else 0)
            n=host*6-max(oa,ob);x=aligned(audio[a,sc],oa,n);y=aligned(audio[b,sc],ob,n)
            comparisons.append(dict(rate=host,scenario=sc,candidate=a,reference=b,candidate_offset=oa,reference_offset=ob,**diff(x,y)))
            for name,lo,hi in (("onset_0_2ms",0,max(2,int(.002*host))),("onset_2_20ms",int(.002*host),int(.02*host)),
                    ("first_100ms",0,int(.1*host)),("steady_1_2s",host,host*2),("release_3_3p1s",host*3,int(host*3.1)),
                    ("late_4_5s",host*4,host*5),("last_100ms",n-host//10,n)):
                windows.append(dict(rate=host,scenario=sc,candidate=a,reference=b,candidate_offset=oa,reference_offset=ob,window=name,**diff(x[lo:hi],y[lo:hi])))
            # MIDI onset/retrigger and note-off windows, no post-hoc alignment.
            for start,ne in events:
                for kind,center in (("note_boundary",start),("midblock_noteon",start+block//2)):
                    if kind=="midblock_noteon" and ne!=16:continue
                    lo=max(0,center-int(host*.002));hi=min(n,center+int(host*.004))
                    if hi-lo<2:continue
                    eventWindows.append(dict(rate=host,scenario=sc,candidate=a,reference=b,candidate_offset=oa,reference_offset=ob,event_frame=center,kind=kind,midi_events=ne,**diff(x[lo:hi],y[lo:hi])))
    for name,rows in (("callbacks.csv",callbacks),("trace-groups.csv",groups),("pooled.csv",pooled),("metrics.csv",metrics),("parity.csv",parity),
        ("comparisons.csv",comparisons),("windows.csv",windows),("event-windows.csv",eventWindows),("matched-cohorts.csv",cohorts)):save(name,rows)
    for mode in "BJP":
        folder,log,lat=run(host,mode,"count-"+mode,count=True);qualify_callbacks(folder,host)
        routes=re.findall(r"CLEAN_WARP_ROUTE_COUNTS,([\d,]+)",log)
        assert len(routes)==len(cases)
        if mode=="B":
            for line in routes:
                sc,s1,s2,n1,n2=map(int,line.split(","))
                assert s1==s2==0 and n1==n2 and n1>0
                if sc<56:assert n1==6769664*(host//48000)
                for osc,n in enumerate((n1,n2)):
                    coverage.append(dict(rate=host,mode=mode,scenario=sc,oscillator=osc,full16_calls=n,starts="",steals="",retirements="",startup_samples="",phase_checks="",wraps="",splits="",backwards=""))
        else:
            for line in re.findall(r"QA_AGGREGATE_COUNTS,([\d,]+)",log):
                sc,o,n,starts,steals,retire,startup,phase,wraps,splits,backs=map(int,line.split(","))
                assert n>0 and starts>24 and phase==n-starts
                assert (wraps>0 and splits>0) if mode=="J" else (wraps==splits==backs==0)
                if sc<56:assert n==6769664*(host//48000) and starts==steals+retire+24
                else:assert starts==steals+retire and retire>0
                coverage.append(dict(rate=host,mode=mode,scenario=sc,oscillator=o,full16_calls=n,starts=starts,steals=steals,retirements=retire,startup_samples=startup,phase_checks=phase,wraps=wraps,splits=splits,backwards=backs))
        save("coverage.csv",coverage)
    for sc in cases:
        for o in (0,1):
            aa=[r for r in coverage if r["rate"]==host and r["scenario"]==sc and r["oscillator"]==o and r["mode"] in "JP"]
            assert len(aa)==2
            b,=[r for r in coverage if r["rate"]==host and r["scenario"]==sc and r["oscillator"]==o and r["mode"]=="B"]
            assert b["full16_calls"]==aa[0]["full16_calls"],(sc,o,b,aa)
            # P has no event counters, but it must see identical lifetime, activity and phase checks.
            for k in ("full16_calls","starts","steals","retirements","startup_samples","phase_checks"):assert aa[0][k]==aa[1][k],(sc,o,k,aa)
    save("coverage.csv",coverage)
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),callbacks=callbacks,groups=groups,pooled=pooled,
    metrics=metrics,parity=parity,comparisons=comparisons,windows=windows,coverage=coverage,limitations=[
    "J/P source-only delay32 is not host compensation; compare B actual same-rate waveform with offline whole-output timing shift as diagnostic, not a production equivalent.",
    "R original 4x, S same 2ms slew 4x: single exploratory reference passes; no paired performance inference for them. B/J paired but deliberately different waveform.",
    "Original seven fixtures unchanged, 56/57 separate note-lifecycle completion fixtures; count passes separate.",
    "Common-band levels and waveform differences are not true alias decomposition or listening proof. No full release regression, factory or DAW tests."
]),indent=2))
print("Actual lifecycle/reference research complete; not release qualification.")
