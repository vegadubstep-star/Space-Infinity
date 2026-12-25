"""Actual X source control packets, count/capture only (not timing or release)."""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
cases=(46,44,51,52,53,54,55,56,57,58); modes=("W","X","X","W")
out=pathlib.Path("release/native-edge-quality/warp-source-packet-capture").resolve();out.mkdir(parents=True,exist_ok=True)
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
    if mode in "WX":env.update(INFINITY_CLEAN_WARP_PROBE="1",INFINITY_CLEAN_WARP_OPT="1",
        INFINITY_LEGACY_DEPENDENCIES="1",INFINITY_QA_FINE_DEPENDENCIES="1")
    if mode in "WX":env.update(INFINITY_QA_WARP_AGGREGATE="1",INFINITY_QA_AMP_DEPENDENCIES="1")
    if mode in "WX":env.update(INFINITY_QA_WARP_AGGREGATE_CANDIDATE="1",INFINITY_QA_AGGREGATE_DIRECT="1",
        INFINITY_QA_DEMAND_AMP="1",INFINITY_QA_DRIVE_DEPENDENCY="1")
    if mode in "WX":env["INFINITY_QA_AGE_GAIN"]="1"
    if mode in "WX":env["INFINITY_QA_AGE_FILTER"]="1"
    if mode in "WX":env.update(INFINITY_QA_PENDING_DRAIN="1",INFINITY_QA_NOISE_AGE="1")
    env["INFINITY_QA_PITCH_DEPENDENCY"]="1"
    env["INFINITY_QA_AGE_PACKET"]="1"
    if mode=="X":env["INFINITY_QA_LFO_COHORT"]="1"
    if negative:env["INFINITY_QA_PITCH_NEGATIVE"]="1"
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
    if count:env.update(INFINITY_QA_COUNT_AGGREGATE="1",INFINITY_COUNT_CLEAN_WARP_PROBE="1",
        INFINITY_QA_COUNT_WARP_CONTROL="1",INFINITY_COUNT_LEGACY_DEPENDENCIES="1",INFINITY_RATE_NO_AUDIO="1")
    assert count and mode=="X"
    env["INFINITY_QA_PACKET_CAPTURE"]=str(folder)
    with (folder/"native-run.log").open("w",encoding="utf8") as log:
        proc=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"4" if mode in "RS" else "1"],env=env,stdout=log,stderr=subprocess.STDOUT)
    log=(folder/"native-run.log").read_text(errors="replace")
    if proc.returncode:print(log[-12000:]);proc.check_returncode()
    selected=re.findall(r"QA_AGGREGATE_MODE,(\d+),(\d+),(\d+)",log)
    if mode in "WX":
        assert len(selected)==len(expected) and {int(sc) for sc,_,_ in selected}==set(expected)
        assert all(int(x)==1 and int(d)==32 for _,x,d in selected)
    else:assert not selected
    direct=re.findall(r"QA_AGG_DIRECT_DEMAND,(\d+),(\d+),(\d+)",log)
    assert len(direct)==len(expected) and all(int(a)==int(b)==(mode in "WX") for _,a,b in direct)
    drive=re.findall(r"QA_DRIVE_DEPENDENCY,(\d+),(\d+)",log)
    assert len(drive)==len(expected) and all(int(v)==(mode in "WX") for _,v in drive)
    age=re.findall(r"QA_AGE_GAIN_MODE,(\d+),(\d+)",log)
    assert len(age)==len(expected) and all(int(v)==1 for _,v in age)
    age2=re.findall(r"QA_AGE_ONSET_FILTER_MODE,(\d+),(\d+)",log)
    assert len(age2)==len(expected) and all(int(v)==2 for _,v in age2)
    tail=re.findall(r"QA_TAIL_AGE,(\d+),(\d+)",log)
    assert len(tail)==len(expected) and all(int(v)==0 for _,v in tail)
    drain=re.findall(r"QA_DRAIN_MODE,(\d+),(\d+)",log)
    assert len(drain)==len(expected) and all(int(v)==(mode in "WX") for _,v in drain)
    noise=re.findall(r"QA_NOISE_AGE_MODE,(\d+),(\d+)",log)
    assert len(noise)==len(expected) and all(int(v)==(mode in "WX") for _,v in noise)
    selectedPitch=re.findall(r"QA_PITCH_MODE,(\d+),(\d+),(\d+)",log)
    assert {int(sc) for sc,_,_ in selectedPitch}==set(expected) and len(selectedPitch)==len(expected)
    assert all(int(v)==1 and int(n)==negative for _,v,n in selectedPitch)
    packet=re.findall(r"QA_AGE_PACKET_MODE,(\d+),(\d+)",log)
    assert sorted((int(sc),int(v)) for sc,v in packet)==sorted((sc,1) for sc in expected)
    cohort=re.findall(r"QA_LFO_COHORT_MODE,(\d+),(\d+)",log)
    assert sorted((int(sc),int(v)) for sc,v in cohort)==sorted((sc,int(mode=="X")) for sc in expected)
    lat={int(sc):int(v) for sc,r,v in re.findall(r"QA_WARP_LATENCY,(\d+),(\d+),(\d+)",log) if int(r)==host}
    assert set(lat)==set(expected) and set(lat.values())=={(115 if host==48000 else 163) if mode in "RS" else (109 if host==48000 else 157)}
    print(host,label,len(expected),"actual cases completed",flush=True)
    return folder,log,lat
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
import gzip, shutil, struct
dtype=np.dtype([("frame","<u8"),("age","<u8"),("sourceN","<u8"),("slot","<u4"),("osc","<u4"),("mode","<u4"),("window","<u4"),
                ("rate","<f8"),("detune","<f8"),("ratios","<f8",(16,)),("spreads","<f8",(16,)),
                ("before","<f8",(16,)),("after","<f8",(16,)),("amount","<f4"),("previous","<f4"),("gain","<f4"),("width","<f4"),("mid","<f4"),("side","<f4")])
assert dtype.itemsize==592
windows=(200,230,700,1000)
def records(log,key):
    return [tuple(line.split(",")[1:]) for line in log.splitlines() if line.startswith(key+",")]
def capture(path,host,sc,t,log,suite):
    with path.open("rb") as f:
        magic,cnt,block,record_size=struct.unpack("<8sQII",f.read(24))
        assert magic==b"SIPK0001" and block==host//375 and record_size==dtype.itemsize
        geo=np.fromfile(f,dtype="<f4",count=64).reshape(2,2,16)
        data=np.fromfile(f,dtype=dtype)
    assert len(data)==cnt and 0<cnt<=4*block*48
    assert len(path.read_bytes())==24+256+cnt*record_size
    assert (str(sc),str(block),str(cnt),str(dtype.itemsize)) in records(log,"QA_SOURCE_PACKET_CAPTURE")
    assert np.all(geo[:,0,:]>0) and np.isfinite(geo).all()
    assert np.all(data["slot"]<24) and np.all(data["osc"]<2) and np.all(data["mode"]==data["osc"]+2)
    assert np.all(data["window"]<4)
    assert np.array_equal((data["frame"]-1)//block,np.asarray(windows)[data["window"]])
    assert len(set(zip(map(int,data["frame"]),map(int,data["slot"]),map(int,data["osc"]))))==cnt
    for field in ("rate","detune","ratios","spreads","before","after","amount","previous","gain","width","mid","side"):
        assert np.isfinite(data[field]).all(),(sc,field)
    assert np.all((data["before"]>=0)&(data["before"]<1)) and np.all((data["after"]>=0)&(data["after"]<1))
    actual_step=(data["rate"][:,None]*data["ratios"])*(1.+data["detune"][:,None]*data["spreads"])
    assert np.all((actual_step>0)&(actual_step<.5))
    end=data["before"]+actual_step
    assert np.array_equal(end-(end>=1),data["after"]),(sc,"actual exact phase advancement")
    # Actual source packet qualification. Window230 includes real MIDI/steal;
    # incomplete generations retained, never treated as full stationary packet.
    result=[];frames=[]
    for w,cb in enumerate(windows):
        x=data[data["window"]==w]
        if len(x):
            frame_counts=np.unique(x["frame"],return_counts=True)[1]
            # Frame-level shared global rate geometry across all notes, not inferred.
            groups={}
            for i,r in enumerate(x):groups.setdefault((int(r["frame"]),int(r["osc"])),[]).append(i)
            same_ratio=same_detune=0
            for ix in groups.values():
                q=x[ix]
                same_ratio+=int(np.all(q["ratios"]==q["ratios"][0]) and np.all(q["spreads"]==q["spreads"][0]))
                same_detune+=int(np.all(q["detune"]==q["detune"][0]))
            frames.append(dict(suite=suite,host=host,scenario=sc,window=w,callback=cb,midi_events=t[cb]["midi_events"],active=t[cb]["active"],released=t[cb]["released"],record_count=len(x),frame_min_calls=int(frame_counts.min()),frame_max_calls=int(frame_counts.max()),frame_source_groups=len(groups),shared_ratio_groups=same_ratio,shared_detune_groups=same_detune))
            # At steady full/no-MIDI callbacks the actual source route must
            # visit all 48 slots each sample for scoped original cases.
            if sc<56 and (t[cb]["active"],t[cb]["released"],t[cb]["midi_events"])==("24","16","0"):
                assert len(x)==block*48 and len(frame_counts)==block and np.all(frame_counts==48),(sc,cb,len(x))
        else:
            frames.append(dict(suite=suite,host=host,scenario=sc,window=w,callback=cb,midi_events=t[cb]["midi_events"],active=t[cb]["active"],released=t[cb]["released"],record_count=0,frame_min_calls=0,frame_max_calls=0,frame_source_groups=0,shared_ratio_groups=0,shared_detune_groups=0))
        keys={}
        for i,r in enumerate(x):keys.setdefault((int(r["slot"]),int(r["osc"]),int(r["age"])),[]).append(i)
        for (slot,osc,age),ix in keys.items():
            a=x[ix];F=a["frame"];nn=a["sourceN"]
            assert np.all(np.diff(F)==1) and np.all(np.diff(nn)==1)
            assert np.array_equal(a["before"][1:],a["after"][:-1]) and np.array_equal(a["previous"][1:],a["amount"][:-1])
            constant={k:bool(np.all(a[k]==a[k][0])) for k in ("rate","detune","amount","ratios","spreads")}
            rate=a["rate"];det=a["detune"];rat=a["ratios"];spr=a["spreads"]
            step=(rate[:,None]*rat)*(1+det[:,None]*spr)
            split=np.full(len(a),.5) if osc==0 else .5+.45*a["amount"].astype(np.float64)
            prev=np.full(len(a),.5) if osc==0 else .5+.45*a["previous"].astype(np.float64)
            ds=split-prev
            mono=bool(np.all(step-ds[:,None]>1e-12))
            phase_error=-1.;event_match=False
            if constant["ratios"] and constant["spreads"]:
                R=np.r_[0,np.cumsum(rate)];D=np.r_[0,np.cumsum(rate*det)]
                ph=a["before"][0]+rat[0]*(R[:,None]+spr[0]*D[:,None])
                p0=ph[:-1]-np.floor(ph[:-1]);p1=ph[1:]-np.floor(ph[1:])
                err=np.abs(p1-a["after"]);phase_error=float(np.max(np.minimum(err,1-err)))
                def events(p,step):
                    e=p+step;d0=p-prev[:,None];d1=e-split[:,None]
                    return np.stack([e>=1,(d0<0)&(d1>=0),(d0>0)&(d1<=0),(d0<1)&(d1>=1),(d0>1)&(d1<=1)])
                event_match=np.array_equal(events(p0,np.diff(ph,axis=0)),events(a["before"],step))
            result.append(dict(suite=suite,host=host,scenario=sc,window=w,callback=cb,slot=slot,osc=osc,age=age,records=len(a),full_packet=int(len(a)==block),**{f"constant_{k}":int(v) for k,v in constant.items()},monotone_relative=int(mono),factorized_phase_max_error=phase_error,factorized_event_match=int(event_match),sourceN_first=int(nn[0]),sourceN_last=int(nn[-1])))
    with path.open("rb") as f,gzip.open(str(path)+".gz","wb",compresslevel=4) as z:shutil.copyfileobj(f,z)
    path.unlink()
    return frames,result
prior=pathlib.Path("docs/warp-lfo-51831784000")
priorNative=read(prior/"native-counts.csv")
priorPacket=read(prior/"packet-coverage.csv")
priorCohort=read(prior/"lfo-cohort-coverage.csv")
priorLegacy=read(prior/"legacy-counts.csv")
priorPitch=read(pathlib.Path("docs/warp-pitch-51802850075/pitch-coverage.csv"))
countNames=("QA_AGGREGATE_COUNTS","QA_AGE_GAIN_COUNTS","QA_AGE_ONSET_FILTER_COUNTS","QA_TAIL_COUNTS","QA_PENDING_SOURCE","QA_DRAIN_COUNTS","QA_NOISE_AGE_COUNTS","QA_FINE_LOCAL_COUNTS","QA_AMP_LOCAL_COUNTS","QA_AMP_DEMAND_COUNTS","QA_DRIVE_LOCAL_COUNTS")
def compare(log,suite,host,selected):
    for name in countNames:
        want=[tuple([r["scenario"],*r["values"].split(",")]) for r in priorNative if r["suite"]==suite and int(r["rate"])==host and r["mode"]=="X" and r["category"]==name]
        assert sorted(records(log,name))==sorted(want),(host,suite,name)
    for sc in selected:
        for name,source,mode,fields in (("QA_AGE_PACKET_COUNTS",priorPacket,"X",("visits","starts","startup","valid","steals")),("QA_LFO_COHORT_COUNTS",priorCohort,"X",("visits","hits","calculated","nonadjacent","builds","groups","members")),("QA_PITCH_COUNTS",priorPitch,"V",("pitch_diff","shared","prepared","unknown_gate","qualified"))):
            p,=[r for r in source if r["suite"]==suite and int(r["rate"])==host and r["mode"]==mode and int(r["scenario"])==sc]
            q,=[r for r in records(log,name) if int(r[0])==sc]
            assert tuple(q[1:])==tuple(p[k] for k in fields),(host,sc,name)
frames=[];packets=[];callbacks=[]
for host in (48000,96000):
    for negative in (False,True):
        suite="negative" if negative else "original";selected=(54,) if negative else cases
        folder,log,lat=run(host,"X",f"{suite}-count-X",count=True,negative=negative)
        rows=qualify_callbacks(folder,host,selected)
        compare(log,suite,host,selected)
        legacy={int(r["scenario"]):r for r in read(folder/"legacy-dependencies-routes.csv")}
        for r in rows:
            sc=int(r["scenario"]);t=get_trace(folder,host,sc)
            assert (len(full(t))==2111 if sc<56 else 100<len(full(t))<2111)
            p,=[x for x in priorLegacy if x["suite"]==suite and int(x["rate"])==host and x["mode"]=="X" and int(x["scenario"])==sc]
            assert legacy[sc]=={k:v for k,v in p.items() if k not in ("suite","rate","mode")}
            f,g=capture(folder/f"source-packets-{sc}.bin",host,sc,t,log,suite);frames.extend(f);packets.extend(g)
            callbacks.append(dict(suite=suite,mode="X",**r))
        save("capture-windows.csv",frames);save("source-packet-qualification.csv",packets);save("callbacks.csv",callbacks)
assert len(callbacks)==22 and len(frames)==88
assert sum(int(r["callbacks"]) for r in callbacks)==49500
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),windows=frames,packets=packets,callbacks=callbacks,limitations=["Read-only capture, count instrumentation; not timing/PCM/release. Source controls, true phases and source outputs captured from exact prior X, with prior route and lifecycle reproduction, not production equivalent. No numerical candidate integrated."]),indent=2))
print("Actual source packet capture and exact X routing/phase checks complete; not release qualification.")
