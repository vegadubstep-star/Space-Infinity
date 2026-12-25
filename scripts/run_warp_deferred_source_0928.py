"""Actual CI-only X/Y exact deferred source frame stage."""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
cases=(46,44,51,52,53,54,55,56,57,58); modes=("X","Y","Y","X")
out=pathlib.Path("release/native-edge-quality/warp-deferred-source").resolve();out.mkdir(parents=True,exist_ok=True)
exe=[p.resolve() for p in pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts").rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
print("QA machine",platform.platform(),platform.processor(),flush=True)
def read(p):
    with p.open(newline="") as f:return list(csv.DictReader(f))
def save(name,rows):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def run(host,mode,label,count=False,negative=False):
    expected=(54,) if negative else cases
    folder=out/f"{host}-{label}";folder.mkdir()
    env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
    env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1",
        INFINITY_QA_WARP_CONTINUITY_SUITE="1",INFINITY_CLEAN_WARP_SUITE="1",INFINITY_QA_LIFECYCLE_REFERENCE="1",INFINITY_QA_NOISE_AGE_SUITE="1")
    if mode!="R":env["INFINITY_QA_WARP_CONTROL_SLEW"]="1"
    if mode in "XY":env.update(INFINITY_CLEAN_WARP_PROBE="1",INFINITY_CLEAN_WARP_OPT="1",
        INFINITY_LEGACY_DEPENDENCIES="1",INFINITY_QA_FINE_DEPENDENCIES="1")
    if mode in "XY":env.update(INFINITY_QA_WARP_AGGREGATE="1",INFINITY_QA_AMP_DEPENDENCIES="1")
    if mode in "XY":env.update(INFINITY_QA_WARP_AGGREGATE_CANDIDATE="1",INFINITY_QA_AGGREGATE_DIRECT="1",
        INFINITY_QA_DEMAND_AMP="1",INFINITY_QA_DRIVE_DEPENDENCY="1")
    if mode in "XY":env["INFINITY_QA_AGE_GAIN"]="1"
    if mode in "XY":env["INFINITY_QA_AGE_FILTER"]="1"
    if mode in "XY":env.update(INFINITY_QA_PENDING_DRAIN="1",INFINITY_QA_NOISE_AGE="1")
    env["INFINITY_QA_PITCH_DEPENDENCY"]="1"
    env["INFINITY_QA_AGE_PACKET"]="1"
    env["INFINITY_QA_LFO_COHORT"]="1"
    if mode=="Y":env["INFINITY_QA_DEFERRED_SOURCE"]="1"
    if negative:env["INFINITY_QA_PITCH_NEGATIVE"]="1"
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
    if count:env.update(INFINITY_QA_COUNT_AGGREGATE="1",INFINITY_COUNT_CLEAN_WARP_PROBE="1",
        INFINITY_QA_COUNT_WARP_CONTROL="1",INFINITY_COUNT_LEGACY_DEPENDENCIES="1",INFINITY_RATE_NO_AUDIO="1")
    with (folder/"native-run.log").open("w",encoding="utf8") as log:
        proc=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"4" if mode in "RS" else "1"],env=env,stdout=log,stderr=subprocess.STDOUT)
    log=(folder/"native-run.log").read_text(errors="replace")
    if proc.returncode:print(log[-12000:]);proc.check_returncode()
    selected=re.findall(r"QA_AGGREGATE_MODE,(\d+),(\d+),(\d+)",log)
    if mode in "XY":
        assert len(selected)==len(expected) and {int(sc) for sc,_,_ in selected}==set(expected)
        assert all(int(x)==1 and int(d)==32 for _,x,d in selected)
    else:assert not selected
    direct=re.findall(r"QA_AGG_DIRECT_DEMAND,(\d+),(\d+),(\d+)",log)
    assert len(direct)==len(expected) and all(int(a)==int(b)==(mode in "XY") for _,a,b in direct)
    drive=re.findall(r"QA_DRIVE_DEPENDENCY,(\d+),(\d+)",log)
    assert len(drive)==len(expected) and all(int(v)==(mode in "XY") for _,v in drive)
    age=re.findall(r"QA_AGE_GAIN_MODE,(\d+),(\d+)",log)
    assert len(age)==len(expected) and all(int(v)==1 for _,v in age)
    age2=re.findall(r"QA_AGE_ONSET_FILTER_MODE,(\d+),(\d+)",log)
    assert len(age2)==len(expected) and all(int(v)==2 for _,v in age2)
    tail=re.findall(r"QA_TAIL_AGE,(\d+),(\d+)",log)
    assert len(tail)==len(expected) and all(int(v)==0 for _,v in tail)
    drain=re.findall(r"QA_DRAIN_MODE,(\d+),(\d+)",log)
    assert len(drain)==len(expected) and all(int(v)==(mode in "XY") for _,v in drain)
    noise=re.findall(r"QA_NOISE_AGE_MODE,(\d+),(\d+)",log)
    assert len(noise)==len(expected) and all(int(v)==(mode in "XY") for _,v in noise)
    selectedPitch=re.findall(r"QA_PITCH_MODE,(\d+),(\d+),(\d+)",log)
    assert {int(sc) for sc,_,_ in selectedPitch}==set(expected) and len(selectedPitch)==len(expected)
    assert all(int(v)==1 and int(n)==negative for _,v,n in selectedPitch)
    packet=re.findall(r"QA_AGE_PACKET_MODE,(\d+),(\d+)",log)
    assert sorted((int(sc),int(v)) for sc,v in packet)==sorted((sc,1) for sc in expected)
    cohort=re.findall(r"QA_LFO_COHORT_MODE,(\d+),(\d+)",log)
    assert sorted((int(sc),int(v)) for sc,v in cohort)==sorted((sc,1) for sc in expected)
    defer=records(log,"QA_DEFERRED_SOURCE")
    assert len(defer)==len(expected) and {int(r[0]) for r in defer}==set(expected)
    assert all(int(r[1])==int(mode=="Y") for r in defer)
    if not count or mode=="X":assert all(tuple(map(int,r[2:]))==(0,0,0) for r in defer)
    lat={int(sc):int(v) for sc,r,v in re.findall(r"QA_WARP_LATENCY,(\d+),(\d+),(\d+)",log) if int(r)==host}
    assert set(lat)==set(expected) and set(lat.values())=={(115 if host==48000 else 163) if mode in "RS" else (109 if host==48000 else 157)}
    print(host,label,len(expected),"actual cases completed",flush=True)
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
def qualify_callbacks(folder,host,expected=cases):
    rows=read(folder/"callbacks.csv")
    assert len(rows)==len(expected) and {int(r["scenario"]) for r in rows}==set(expected)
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


prior=pathlib.Path("docs/warp-lfo-51831784000")
reference={(r["suite"],int(r["rate"]),int(r["scenario"])):r["X1"] for r in read(prior/"parity.csv")}
assert len(reference)==22
priorCounts=read(prior/"native-counts.csv")
priorPitch=read(pathlib.Path("docs/warp-pitch-51802850075/pitch-coverage.csv"))
priorLegacy=read(prior/"legacy-counts.csv")
priorCohort=read(prior/"lfo-cohort-coverage.csv")
countNames=("QA_AGGREGATE_COUNTS","QA_AGE_GAIN_COUNTS","QA_AGE_ONSET_FILTER_COUNTS","QA_TAIL_COUNTS","QA_PENDING_SOURCE","QA_DRAIN_COUNTS","QA_NOISE_AGE_COUNTS","QA_FINE_LOCAL_COUNTS","QA_AMP_LOCAL_COUNTS","QA_AMP_DEMAND_COUNTS","QA_DRIVE_LOCAL_COUNTS")
def records(log,key):
    return [tuple(line.split(",")[1:]) for line in log.splitlines() if line.startswith(key+",")]
def row(data,sc):
    q,=[r for r in data if int(r[0])==sc];return tuple(map(int,q[1:]))
callbacks=[];groups=[];pooled=[];metrics=[];parity=[];cohorts=[];countRows=[];packetRows=[];legacyRows=[];cohortRows=[];deferredRows=[]
for host in (48000,96000):
    for negative in (False,True):
        selected=(54,) if negative else cases
        suite="negative" if negative else "original"
        local={};hashes={};deadline=1000/375
        for i,mode in enumerate(modes):
            label=f"{suite}-pass{i}-{mode}"
            folder,log,lat=run(host,mode,label,negative=negative)
            for r in qualify_callbacks(folder,host,selected):
                sc=int(r["scenario"]);t=get_trace(folder,host,sc)
                assert (len(full(t))==2111 if sc<56 else 100<len(full(t))<2111)
                assert timing(t,deadline)["misses"]==int(r["misses"])
                callbacks.append(dict(suite=suite,label=label,mode=mode,reported_plugin_latency=lat[sc],extra_source_latency=32,**r))
                local[i,sc]=t
                for name,g in (("all",t),("full_no_midi",full(t))):groups.append(dict(suite=suite,rate=host,scenario=sc,label=label,mode=mode,group=name,**timing(g,deadline)))
                x,h=read_wav(folder/f"render-0-8-{sc}.wav",host);hashes[i,sc]=h
                metrics.append(dict(suite=suite,rate=host,scenario=sc,label=label,mode=mode,pcm_sha256=h,**general(x,host)))
        for sc in selected:
            expected=reference[suite,host,sc];actual=[hashes[i,sc] for i in range(4)]
            exact=all(h==expected for h in actual)
            parity.append(dict(suite=suite,rate=host,scenario=sc,exact=exact,X0=actual[0],Y1=actual[1],Y2=actual[2],X3=actual[3],expected=expected))
            assert exact,parity[-1]
            for mode,inds in (("X",(0,3)),("Y",(1,2))):
                t=[r for i in inds for r in local[i,sc]]
                for name,g in (("all",t),("full_no_midi",full(t))):pooled.append(dict(suite=suite,rate=host,scenario=sc,mode=mode,group=name,**timing(g,deadline)))
            for ai,bi in ((0,1),(3,2)):
                matched={}
                for ar,br in zip(local[ai,sc],local[bi,sc]):
                    ka=tuple(int(ar[k]) for k in ("active","released","midi_events"));kb=tuple(int(br[k]) for k in ("active","released","midi_events"));assert ka==kb
                    matched.setdefault(ka,[]).append((ar,br))
                for state,g in matched.items():
                    at=timing([q[0] for q in g],deadline);bt=timing([q[1] for q in g],deadline)
                    cohorts.append(dict(suite=suite,rate=host,scenario=sc,pair=f"{ai}-{bi}",active=state[0],released=state[1],midi=state[2],n=len(g),**{"X_"+k:v for k,v in at.items()},**{"Y_"+k:v for k,v in bt.items()}))
        for name,rows in (("callbacks",callbacks),("trace-groups",groups),("pooled",pooled),("metrics",metrics),("parity",parity),("matched-cohorts",cohorts)):save(name+".csv",rows)
        for mode in "XY":
            folder,log,lat=run(host,mode,f"{suite}-count-{mode}",count=True,negative=negative)
            qualify_callbacks(folder,host,selected)
            native={key:records(log,key) for key in countNames}
            for key,rows in native.items():
                expected=[tuple([r["scenario"],*r["values"].split(",")]) for r in priorCounts if r["suite"]==suite and int(r["rate"])==host and r["mode"]=="X" and r["category"]==key]
                assert sorted(rows)==sorted(expected),(key,rows,expected)
                assert len(rows)==len(selected)*(2 if key=="QA_AGGREGATE_COUNTS" else 1)
                for r in rows:countRows.append(dict(suite=suite,rate=host,mode=mode,scenario=r[0],category=key,values=",".join(r[1:])))
            defer=records(log,"QA_DEFERRED_SOURCE")
            pitch=records(log,"QA_PITCH_COUNTS");assert len(pitch)==len(selected)
            packet=records(log,"QA_AGE_PACKET_COUNTS");assert len(packet)==len(selected)
            cohort=records(log,"QA_LFO_COHORT_COUNTS");assert len(cohort)==len(selected)
            legacy={int(r["scenario"]):r for r in read(folder/"legacy-dependencies-routes.csv")}
            assert set(legacy)==set(selected)
            for sc in selected:
                p=next(r for r in priorPitch if r["suite"]==suite and int(r["rate"])==host and int(r["scenario"])==sc and r["mode"]=="V")
                assert row(pitch,sc)==tuple(int(p[k]) for k in ("pitch_diff","shared","prepared","unknown_gate","qualified"))
                pl=next(r for r in priorLegacy if r["suite"]==suite and int(r["rate"])==host and int(r["scenario"])==sc and r["mode"]=="X")
                assert legacy[sc]=={k:v for k,v in pl.items() if k not in ("suite","rate","mode")},(legacy[sc],pl)
                legacyRows.append(dict(suite=suite,rate=host,mode=mode,**legacy[sc]))
                g=row(native["QA_AGE_GAIN_COUNTS"],sc)
                f=row(native["QA_AGE_ONSET_FILTER_COUNTS"],sc)
                d=row(native["QA_DRAIN_COUNTS"],sc)
                assert g[:4]==f[:4]
                wanted=(*g[:4],d[0])
                actual=row(packet,sc)
                assert actual==wanted,(host,mode,sc,actual,wanted)
                packetRows.append(dict(suite=suite,rate=host,scenario=sc,mode=mode,visits=actual[0],starts=actual[1],startup=actual[2],valid=actual[3],steals=actual[4]))
                q=row(cohort,sc);assert len(q)==7
                visits,hits,calculated,nonadj,builds,ngroups,members=q
                pc=next(r for r in priorCohort if r["suite"]==suite and int(r["rate"])==host and int(r["scenario"])==sc and r["mode"]=="X")
                assert q==tuple(int(pc[k]) for k in ("visits","hits","calculated","nonadjacent","builds","groups","members"))
                selectedMode,submitted,flushed,peak=row(defer,sc)
                total=sum(int(r[2]) for r in native["QA_AGGREGATE_COUNTS"] if int(r[0])==sc)
                assert (submitted,flushed,peak)==((total,total,48) if mode=="Y" else (0,0,0))
                deferredRows.append(dict(suite=suite,rate=host,scenario=sc,mode=mode,selected=selectedMode,submitted=submitted,flushed=flushed,peak=peak))
                if sc in (46,56):assert q==(0,)*7,(host,mode,sc,q)
                else:
                    assert visits==hits+calculated and hits>0 and calculated>0 and 0<=nonadj<=hits,(host,mode,sc,q)
                    assert 0<ngroups<=members and builds>0,(host,mode,sc,q)
                cohortRows.append(dict(suite=suite,rate=host,scenario=sc,mode=mode,visits=visits,hits=hits,calculated=calculated,nonadjacent=nonadj,builds=builds,groups=ngroups,members=members))
            save("deferred-source-coverage.csv",deferredRows)
            save("lfo-cohort-coverage.csv",cohortRows)
            save("native-counts.csv",countRows);save("packet-coverage.csv",packetRows);save("legacy-counts.csv",legacyRows)
assert len(parity)==22 and len(callbacks)==88 and len(packetRows)==44 and len(cohortRows)==44 and len(deferredRows)==44
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),callbacks=callbacks,groups=groups,pooled=pooled,metrics=metrics,parity=parity,cohorts=cohorts,counts=countRows,packet=packetRows,legacy=legacyRows,lfo_cohort=cohortRows,deferred=deferredRows,limitations=[
"CI research only; X vs Y exact read-before-write frame-local source scheduling; same numerical DSP, 32-sample source latency, 16x2 full taps, all prior 10 cases at each rate and negative local pitch fallback; ABBA separately counted. X is not production equivalent. No full ordinary tests, preset audit, installer, DAW or listening."
]),indent=2))
print("Actual X/Y deferred source research complete; not release qualification.")
