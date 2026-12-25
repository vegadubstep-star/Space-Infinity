"""Actual X downstream note packets, count/capture only (not timing or release)."""
import csv, hashlib, json, math, os, pathlib, platform, re, subprocess, wave
import numpy as np
cases=(46,44,51,52,53,54,55,56,57,58); modes=("W","X","X","W")
out=pathlib.Path("release/native-edge-quality/warp-note-packet-capture").resolve();out.mkdir(parents=True,exist_ok=True)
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
    env["INFINITY_QA_NOTE_CAPTURE"]=str(folder)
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
from note_packet_validator_0928 import qualification as capture, records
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
            f,g=capture(folder/f"note-packets-{sc}.bin",host,sc,t,log,suite);frames.extend(f);packets.append(g)
            callbacks.append(dict(suite=suite,mode="X",**r))
        save("capture-windows.csv",frames);save("note-packet-qualification.csv",packets);save("callbacks.csv",callbacks)
assert len(callbacks)==22 and len(frames)==242
assert sum(int(r["callbacks"]) for r in callbacks)==49500
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),windows=frames,packets=packets,callbacks=callbacks,limitations=["Read-only capture, count instrumentation; not timing/PCM/release. Actual prior X downstream filter/colour/onset and post state, with exact native offline per-record numeric replay and prior route/lifecycle reproduction. Not production equivalence, not a general nonlinear route proof. Post scalar replay is reported independently. No numerical candidate integrated."]),indent=2))
assert sum(r["records"] for r in packets)>0
assert all(r["exact_stage_replays"]==r["records"] for r in packets)
assert all(r["draining"]>0 for r in packets)
assert all(r["early_records"]>0 for r in packets if r["scenario"]>=56)
print("Actual note packet capture and X routing/replay checks complete; not release qualification.")

