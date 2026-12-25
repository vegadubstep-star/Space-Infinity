"""Actual CI-only old pending source and downstream generation drain."""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
cases=(46,44,51,52,53,54,55,56,57,58); modes=("N","U","U","N")
out=pathlib.Path("release/native-edge-quality/warp-noise-age").resolve();out.mkdir(parents=True,exist_ok=True)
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
        INFINITY_QA_WARP_CONTINUITY_SUITE="1",INFINITY_CLEAN_WARP_SUITE="1",INFINITY_QA_LIFECYCLE_REFERENCE="1",INFINITY_QA_NOISE_AGE_SUITE="1")
    if mode!="R":env["INFINITY_QA_WARP_CONTROL_SLEW"]="1"
    if mode in "BNU":env.update(INFINITY_CLEAN_WARP_PROBE="1",INFINITY_CLEAN_WARP_OPT="1",
        INFINITY_LEGACY_DEPENDENCIES="1",INFINITY_QA_FINE_DEPENDENCIES="1")
    if mode in "NU":env.update(INFINITY_QA_WARP_AGGREGATE="1",INFINITY_QA_AMP_DEPENDENCIES="1")
    if mode in "NU":env.update(INFINITY_QA_WARP_AGGREGATE_CANDIDATE="1",INFINITY_QA_AGGREGATE_DIRECT="1",
        INFINITY_QA_DEMAND_AMP="1",INFINITY_QA_DRIVE_DEPENDENCY="1")
    if mode in "NU":env["INFINITY_QA_AGE_GAIN"]="1"
    if mode in "NU":env["INFINITY_QA_AGE_FILTER"]="1"
    if mode=="U":env.update(INFINITY_QA_PENDING_DRAIN="1",INFINITY_QA_NOISE_AGE="1")
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
    if count:env.update(INFINITY_QA_COUNT_AGGREGATE="1",INFINITY_COUNT_CLEAN_WARP_PROBE="1",
        INFINITY_QA_COUNT_WARP_CONTROL="1",INFINITY_COUNT_LEGACY_DEPENDENCIES="1",INFINITY_RATE_NO_AUDIO="1")
    with (folder/"native-run.log").open("w",encoding="utf8") as log:
        proc=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"4" if mode in "RS" else "1"],env=env,stdout=log,stderr=subprocess.STDOUT)
    log=(folder/"native-run.log").read_text(errors="replace")
    if proc.returncode:print(log[-12000:]);proc.check_returncode()
    selected=re.findall(r"QA_AGGREGATE_MODE,(\d+),(\d+),(\d+)",log)
    if mode in "NU":
        assert len(selected)==len(cases) and {int(sc) for sc,_,_ in selected}==set(cases)
        assert all(int(x)==1 and int(d)==32 for _,x,d in selected)
    else:assert not selected
    direct=re.findall(r"QA_AGG_DIRECT_DEMAND,(\d+),(\d+),(\d+)",log)
    assert len(direct)==len(cases) and all(int(a)==int(b)==(mode in "NU") for _,a,b in direct)
    drive=re.findall(r"QA_DRIVE_DEPENDENCY,(\d+),(\d+)",log)
    assert len(drive)==len(cases) and all(int(v)==(mode in "NU") for _,v in drive)
    age=re.findall(r"QA_AGE_GAIN_MODE,(\d+),(\d+)",log)
    assert len(age)==len(cases) and all(int(v)=={"B":0,"N":1,"U":1}[mode] for _,v in age)
    age2=re.findall(r"QA_AGE_ONSET_FILTER_MODE,(\d+),(\d+)",log)
    assert len(age2)==len(cases) and all(int(v)=={"B":0,"N":2,"U":2}[mode] for _,v in age2)
    tail=re.findall(r"QA_TAIL_AGE,(\d+),(\d+)",log)
    assert len(tail)==len(cases) and all(int(v)==0 for _,v in tail)
    drain=re.findall(r"QA_DRAIN_MODE,(\d+),(\d+)",log)
    assert len(drain)==len(cases) and all(int(v)==(mode=="U") for _,v in drain)
    noise=re.findall(r"QA_NOISE_AGE_MODE,(\d+),(\d+)",log)
    assert len(noise)==len(cases) and all(int(v)==(mode=="U") for _,v in noise)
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

callbacks=[];groups=[];pooled=[];metrics=[];parity=[];windows=[];comparisons=[];coverage=[];eventsOut=[];cohorts=[];ageCoverage=[]
reference={(int(r["rate"]),int(r["scenario"]),r["mode"]):r["pcm_sha256"] for r in read(pathlib.Path("docs/warp-tail-age-51766464807/metrics.csv")) if r["label"] in ("reference-B","pass0-N")}
assert len(reference)==40
prior=read(pathlib.Path("docs/warp-tail-age-51766464807/coverage.csv"))
assert len(prior)==80
priorQ={(int(r["rate"]),int(r["scenario"])):r["pcm_sha256"] for r in read(pathlib.Path("docs/warp-pending-drain-51780506591/metrics.csv")) if r["label"]=="pass1-Q"}
assert len(priorQ)==12
# The first native U run completed its full 48k audio matrix before its
# fixture-coverage assertion failed. Require that exact PCM again.
priorU48={(int(r["rate"]),int(r["scenario"])):r["pcm_sha256"] for r in read(pathlib.Path("docs/warp-noise-age-51788306803/metrics.csv")) if r["label"]=="pass1-U"}
assert len(priorU48)==10 and set(priorU48)=={(48000,sc) for sc in cases}
onsetCoverage=[];tailCoverage=[];pendingCoverage=[];drainCoverage=[];noiseCoverage=[]
for host in (48000,96000):
    local={};hashes={};latencies={};audio={};deadline=1000/375;block=host//375
    labels=[(f"pass{p}-{m}",m) for p,m in enumerate(modes)]+[("reference-B","B")]
    for label,mode in labels:
        folder,log,lat=run(host,mode,label)
        for r in qualify_callbacks(folder,host):
            sc=int(r["scenario"]);trace=get_trace(folder,host,sc)
            assert (len(full(trace))==2111 if sc<56 else 100<len(full(trace))<2111)
            assert timing(trace,deadline)["misses"]==int(r["misses"])
            local[label,sc]=trace;latencies[mode,sc]=lat[sc]
            callbacks.append(dict(label=label,mode=mode,reported_plugin_latency=lat[sc],extra_source_latency=32 if mode in "NU" else 0,**r))
            for name,g in (("all",trace),("full_no_midi",full(trace))):
                groups.append(dict(rate=host,scenario=sc,label=label,mode=mode,group=name,**timing(g,deadline)))
            x,h=read_wav(folder/f"render-0-8-{sc}.wav",host);hashes[label,sc]=h
            metrics.append(dict(rate=host,scenario=sc,label=label,mode=mode,pcm_sha256=h,**general(x,host)))
            audio.setdefault((mode,sc),x)
    for sc in cases:
        assert hashes["reference-B",sc]==reference[host,sc,"B"]
        for mode,indices in (("N",(0,3)),("U",(1,2))):
            ls=[f"pass{i}-{mode}" for i in indices]
            expected=priorQ.get((host,sc)) if mode=="U" else reference.get((host,sc,mode))
            exact=hashes[ls[0],sc]==hashes[ls[1],sc]
            if expected:exact=exact and hashes[ls[0],sc]==expected
            if mode=="U" and host==48000:
                exact=exact and hashes[ls[0],sc]==priorU48[host,sc]
            parity.append(dict(rate=host,scenario=sc,mode=mode,exact=exact,first=hashes[ls[0],sc],second=hashes[ls[1],sc],expected=expected or ""))
            assert exact,parity[-1]
            t=[r for l in ls for r in local[l,sc]]
            for name,g in (("all",t),("full_no_midi",full(t))):
                pooled.append(dict(rate=host,scenario=sc,mode=mode,group=name,**timing(g,deadline)))
        for ai,bi in ((0,1),(3,2)):
            a,b=modes[ai],modes[bi];matched={}
            for ar,br in zip(local[f"pass{ai}-{a}",sc],local[f"pass{bi}-{b}",sc]):
                ka=tuple(int(ar[k]) for k in ("active","released","midi_events"))
                kb=tuple(int(br[k]) for k in ("active","released","midi_events"))
                matched.setdefault((*ka,*kb),[]).append((ar,br))
            for state,g in matched.items():
                at=timing([q[0] for q in g],deadline);bt=timing([q[1] for q in g],deadline)
                cohorts.append(dict(rate=host,scenario=sc,pair=f"{ai}-{bi}",baseline=a,candidate=b,
                  A_active=state[0],A_released=state[1],A_midi=state[2],B_active=state[3],B_released=state[4],B_midi=state[5],
                  n=len(g),A_misses=at["misses"],B_misses=bt["misses"],A_mean_ms=at["mean_ms"],B_mean_ms=bt["mean_ms"],
                  A_p999_ms=at["p999_ms"],B_p999_ms=bt["p999_ms"],A_median_raw_cycles=at["median_raw_cycles"],B_median_raw_cycles=bt["median_raw_cycles"]))
        trace=local["pass0-N",sc]
        events=[(int(r["index"])*block,int(r["midi_events"])) for r in trace if int(r["midi_events"])]
        assert events[0]==(0,8)
        if sc>=56:assert events[-1]==(host*3,8)
        for a,b,extra in (("N","B",32),("U","B",32),("U","N",32),("N","B",0),("U","B",0)):
            oa=latencies[a,sc]+extra;ob=latencies[b,sc]+(extra if b in "NU" else 0)
            n=host*6-max(oa,ob);x=aligned(audio[a,sc],oa,n);y=aligned(audio[b,sc],ob,n)
            base=dict(rate=host,scenario=sc,candidate=a,reference=b,candidate_offset=oa,reference_offset=ob)
            comparisons.append(dict(**base,**diff(x,y)))
            for name,lo,hi in (("onset_0_2ms",0,int(.002*host)),("onset_2_20ms",int(.002*host),int(.02*host)),
                ("first_100ms",0,int(.1*host)),("steady_1_2s",host,host*2),("release_3_3p1s",host*3,int(host*3.1)),
                ("late_4_5s",host*4,host*5),("last_100ms",n-host//10,n)):
                windows.append(dict(**base,window=name,**diff(x[lo:hi],y[lo:hi])))
            for start,ne in events:
                for kind,center in (("note_boundary",start),("midblock_noteon",start+block//2)):
                    if kind=="midblock_noteon" and ne!=16:continue
                    lo=max(0,center-int(host*.002));hi=min(n,center+int(host*.004))
                    if hi-lo>=2:eventsOut.append(dict(**base,event_frame=center,kind=kind,midi_events=ne,**diff(x[lo:hi],y[lo:hi])))
    for name,rows in (("callbacks.csv",callbacks),("trace-groups.csv",groups),("pooled.csv",pooled),("metrics.csv",metrics),
        ("parity.csv",parity),("comparisons.csv",comparisons),("windows.csv",windows),("event-windows.csv",eventsOut),("matched-cohorts.csv",cohorts)):save(name,rows)
    for mode in "NU":
        folder,log,lat=run(host,mode,"count-"+mode,count=True);qualify_callbacks(folder,host)
        routes=re.findall(r"QA_AGGREGATE_COUNTS,([\d,]+)",log);assert len(routes)==2*len(cases)
        ac=re.findall(r"QA_AGE_GAIN_COUNTS,([\d,]+)",log);assert len(ac)==len(cases)
        oc=re.findall(r"QA_AGE_ONSET_FILTER_COUNTS,([\d,]+)",log);assert len(oc)==len(cases)
        tail=re.findall(r"QA_TAIL_COUNTS,([\d,]+)",log);pending=re.findall(r"QA_PENDING_SOURCE,([^\r\n]+)",log)
        assert len(tail)==len(pending)==len(cases)
        dr=re.findall(r"QA_DRAIN_COUNTS,([\d,]+)",log)
        assert len(dr)==len(cases)
        drain={}
        for line in dr:
            sc,st,frames,packets,resets,tailframes=map(int,line.split(","))
            if mode=="N":assert st==frames==packets==resets==tailframes==0
            else:assert st>0 and frames==32*st and packets==2*frames and resets==st and tailframes>0
            drain[sc]=(st,frames,packets,resets,tailframes)
            drainCoverage.append(dict(rate=host,mode=mode,scenario=sc,steals=st,frames=frames,packets=packets,resets=resets,tail_frames=tailframes))
        for line in tail:
            sc,old,ret,emitted,stranded=map(int,line.split(","))
            assert old==ret==emitted==stranded==0
            tailCoverage.append(dict(rate=host,mode=mode,scenario=sc,old=old,retire=ret,emitted=emitted,stranded=stranded))
        for line in pending:
            q=line.split(",");sc=int(q[0]);counts=list(map(int,q[1:5]));energies=list(map(float,q[5:]))
            assert len(energies)==4 and all(math.isfinite(x) and x>=0 for x in energies)
            assert counts[0]>0 and counts[1]>0
            if mode=="U":assert counts[0]==counts[1]==drain[sc][1]
            if mode=="U":
                r,=[r for r in pendingCoverage if r["rate"]==host and r["scenario"]==sc and r["mode"]=="N"]
                assert tuple(r[f"count{i}"] for i in range(4))==tuple(counts)
                assert tuple(r[f"energy{i}"] for i in range(4))==tuple(energies)
            pendingCoverage.append(dict(rate=host,mode=mode,scenario=sc,**{f"count{i}":v for i,v in enumerate(counts)},**{f"energy{i}":v for i,v in enumerate(energies)}))
        nc=re.findall(r"QA_NOISE_AGE_COUNTS,([\d,]+)",log);assert len(nc)==len(cases)
        noise={}
        for line in nc:
            sc,v,generated,emitted,old,draining=map(int,line.split(","))
            if mode=="N":assert v==generated==emitted==old==draining==0
            else:
                assert v>0 and draining==drain[sc][1] and old<=draining and emitted<=v and generated<=v
                # 54 overwrites the only noise matrix route (target 11)
                # with pitch (target 25); it is a separate no-noise fallback.
                if sc in (51,52,53):assert generated>0 and emitted>0 and old>0,(host,sc,line)
                else:assert generated==emitted==old==0,(host,sc,line)
            noise[sc]=v
            noiseCoverage.append(dict(rate=host,mode=mode,scenario=sc,visits=v,generated=generated,emitted=emitted,old=old,draining=draining))
        age={};onset={}
        for line in ac:
            sc,v,st,su,va,dr=map(int,line.split(","))
            assert v==su+va and dr<=va and (mode=="N" or v==noise[sc])
            age[sc]=(v,st,su,va,dr)
            ageCoverage.append(dict(rate=host,mode=mode,scenario=sc,visits=v,starts=st,startup=su,valid=va,delayed_nonzero_drive=dr))
        for line in oc:
            sc,v,st,su,va,fc,res,fade=map(int,line.split(","))
            if mode=="K":assert v==st==su==va==fc==res==fade==0
            else:
                assert (v,st,su,va)==age[sc][:4] and 0<fade<=va and 0<=fc<=va and 0<=res<=va,(host,mode,sc,line)
                if sc==58:assert fc>0,(host,mode,line)
            onset[sc]=(v,st,su,va,fc,res,fade)
            onsetCoverage.append(dict(rate=host,mode=mode,scenario=sc,visits=v,starts=st,startup=su,valid=va,changed_fc=fc,changed_res=res,changed_fade=fade))
        for line in routes:
            sc,o,n,starts,steals,retire,startup,phase,wraps,splits,backs=map(int,line.split(","))
            keys=("full16_calls","starts","steals","retirements","startup_samples","phase_checks","wraps","splits","backwards")
            values=(n,starts,steals,retire,startup,phase,wraps,splits,backs)
            r,=[q for q in prior if int(q["rate"])==host and int(q["scenario"])==sc and int(q["oscillator"])==o and q["mode"]=="N"]
            assert tuple(int(r[k]) for k in keys)==values,(mode,host,sc,o,r,values)
            assert n>0 and starts>0 and age[sc][:3]==(n,starts,startup),(mode,host,sc,o,age[sc],values)
            coverage.append(dict(rate=host,mode=mode,scenario=sc,oscillator=o,**dict(zip(keys,values))))
        save("noise-coverage.csv",noiseCoverage);save("drain-coverage.csv",drainCoverage);save("tail-coverage.csv",tailCoverage);save("pending-coverage.csv",pendingCoverage);save("coverage.csv",coverage);save("age-coverage.csv",ageCoverage);save("onset-filter-coverage.csv",onsetCoverage)
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),callbacks=callbacks,groups=groups,pooled=pooled,
    metrics=metrics,parity=parity,comparisons=comparisons,windows=windows,coverage=coverage,age_coverage=ageCoverage,onset_filter_coverage=onsetCoverage,tail_coverage=tailCoverage,pending_coverage=pendingCoverage,drain_coverage=drainCoverage,noise_coverage=noiseCoverage,limitations=[
    "U extends Q with note-local noise contribution and centre-weight age, captured before existing prefilter/VCA paths and preserved during steals. No speculative future edge corrections; normal retirement pending still dropped, global controls and some local parameters not fully aligned. Ten existing fixtures including three actual local-noise cases and separate local pitch fallback54; not release coverage.",
    "New source/lifetime still advances at real MIDI boundary, downstream slot reset deferred to first valid new source, old processed tail starts from drained last output. Neither audio equivalence nor full sound/CPU fix inferred.",
    "N/U/U/N both host rates; N/B prior exact, U repeated exact, independently verified first 48k U exact, six no-noise Q references exact, full route/age and pending count/energy exact, actual drain/reset/noise proof. No production, regression/factory/installer/DAW."
]),indent=2))
print("Actual noise age research complete; not release qualification.")
