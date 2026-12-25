"""Actual V diagnostic clocks; not release or production timing."""
import csv, hashlib,json, os,pathlib,platform,re,subprocess,wave
import numpy as np
cases=(46,44,53,54)
out=pathlib.Path("release/native-edge-quality/warp-v-stage").resolve();out.mkdir(parents=True,exist_ok=True)
prior=pathlib.Path("docs/warp-pitch-51802850075")
def read(p):
    with p.open(newline="") as f:return list(csv.DictReader(f))
def save(name,rows):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
reference={(int(r["rate"]),int(r["scenario"])):r["V1"] for r in read(prior/"parity.csv") if r["suite"]=="original"}
assert len(reference)==20
expected_counts=[r for r in read(prior/"native-counts.csv") if r["suite"]=="original" and r["mode"]=="V"]
expected_pitch=[r for r in read(prior/"pitch-coverage.csv") if r["suite"]=="original" and r["mode"]=="V"]
exe=[p.resolve() for p in pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts").rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
print("QA machine",platform.platform(),platform.processor(),flush=True)
def run(host,mode,label,count=False):
    folder=out/f"{host}-{label}";folder.mkdir()
    env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
    env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1",
        INFINITY_QA_WARP_CONTINUITY_SUITE="1",INFINITY_CLEAN_WARP_SUITE="1",INFINITY_QA_LIFECYCLE_REFERENCE="1",INFINITY_QA_NOISE_AGE_SUITE="1",
        INFINITY_QA_WARP_CONTROL_SLEW="1",INFINITY_CLEAN_WARP_PROBE="1",INFINITY_CLEAN_WARP_OPT="1",INFINITY_LEGACY_DEPENDENCIES="1",
        INFINITY_QA_FINE_DEPENDENCIES="1",INFINITY_QA_WARP_AGGREGATE="1",INFINITY_QA_AMP_DEPENDENCIES="1",
        INFINITY_QA_WARP_AGGREGATE_CANDIDATE="1",INFINITY_QA_AGGREGATE_DIRECT="1",INFINITY_QA_DEMAND_AMP="1",
        INFINITY_QA_DRIVE_DEPENDENCY="1",INFINITY_QA_AGE_GAIN="1",INFINITY_QA_AGE_FILTER="1",INFINITY_QA_PENDING_DRAIN="1",
        INFINITY_QA_NOISE_AGE="1",INFINITY_QA_PITCH_DEPENDENCY="1",INFINITY_QA_V_STAGE_SUITE="1",INFINITY_STAGE_PROFILE=str(mode))
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
    if count:env.update(INFINITY_QA_COUNT_AGGREGATE="1",INFINITY_COUNT_CLEAN_WARP_PROBE="1",INFINITY_QA_COUNT_WARP_CONTROL="1",INFINITY_COUNT_LEGACY_DEPENDENCIES="1",INFINITY_RATE_NO_AUDIO="1")
    with (folder/"native-run.log").open("w") as f:r=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"1"],env=env,stdout=f,stderr=subprocess.STDOUT)
    log=(folder/"native-run.log").read_text(errors="replace")
    if r.returncode:print(log[-12000:]);r.check_returncode()
    for name,vals in (("QA_AGGREGATE_MODE",(1,32)),("QA_AMP_DEPENDENCIES",(1,)),("QA_AGG_DIRECT_DEMAND",(1,1)),("QA_DRIVE_DEPENDENCY",(1,)),("QA_AGE_GAIN_MODE",(1,)),("QA_AGE_ONSET_FILTER_MODE",(2,)),("QA_TAIL_AGE",(0,)),("QA_DRAIN_MODE",(1,)),("QA_NOISE_AGE_MODE",(1,)),("QA_PITCH_MODE",(1,0)),("QA_WARP_LATENCY",(host,109 if host==48000 else 157))):
        lines=[tuple(map(int,l.split(",")[1:])) for l in log.splitlines() if l.startswith(name+",")]
        assert sorted(lines)==sorted((sc,*vals) for sc in cases),(name,lines)
    cb=read(folder/"callbacks.csv")
    assert {int(r["scenario"]) for r in cb}==set(cases) and len(cb)==4
    for r in cb:
        for k,v in dict(rate=host,block=host//375,voices=16,notes=8,callbacks=2250,peak_active=24,peak_released=16,final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[k])==v,(host,mode,k,r)
    return folder,log,cb
def timings(rows):
    w=np.array([float(r["milliseconds"]) for r in rows])
    d=1000/375
    return dict(n=len(w),mean_ms=float(w.mean()),p50_ms=float(np.percentile(w,50)),p95_ms=float(np.percentile(w,95)),p99_ms=float(np.percentile(w,99)),p999_ms=float(np.percentile(w,99.9)),max_ms=float(w.max()),p999_slack_ms=float(d-np.percentile(w,99.9)),misses=int((w>d).sum()),median_raw_cycles=float(np.median([int(r["thread_cycles"]) for r in rows])))
callbacks=[];parity=[];groups=[];stages=[];coverage=[]
for host in (48000,96000):
    block=host//375
    for i,mode in enumerate((0,3,4,4,3,0)):
        folder,log,cb=run(host,mode,f"pass{i}-mode{mode}")
        for r in cb:
            sc=int(r["scenario"]);callbacks.append(dict(pass_number=i,profile_mode=mode,**r))
            wav=folder/f"render-0-8-{sc}.wav"
            with wave.open(str(wav),"rb") as f:
                assert (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())==(host,2,3,host*6)
                sha=hashlib.sha256(f.readframes(f.getnframes())).hexdigest()
            assert sha==reference[host,sc],(host,sc,mode,sha,reference[host,sc])
            parity.append(dict(rate=host,scenario=sc,pass_number=i,profile_mode=mode,pcm_sha256=sha,exact_prior_V=True))
            files=list(folder.glob(f"callback-trace-{host}-{block}-16-8-{sc}-0-*.csv"));assert len(files)==1
            raw=read(files[0]);assert len(raw)==2250
            full=[j for j,r in enumerate(raw) if (r["active"],r["released"],r["midi_events"])==("24","16","0")];assert len(full)==2111
            assert timings(raw)["misses"]==int(r["misses"])
            for name,rrows in (("all",raw),("full_no_midi",[raw[j] for j in full])):
                groups.append(dict(rate=host,scenario=sc,pass_number=i,profile_mode=mode,group=name,**timings(rrows)))
            if mode==0:continue
            q=read(files[0].with_name("stage-"+files[0].name));assert len(q)==2250
            for j,(a,b) in enumerate(zip(raw,q)):
                for k in ("index","active","released","midi_events","thread_cycles"):assert a[k]==b[k],(host,sc,k,j,a,b)
                assert float(a["milliseconds"])==float(b["wall_ms"]) and float(a["deadline_ms"])==float(b["deadline_ms"])
                chunks=int(b["host_chunks"]);assert chunks in (1,block//64)
                assert int(b["rendered_frames"])==block and int(b["sampled_frames"])==block//16
                for k in ("render_setup","sample_loop","render_after","host_chunk_setup","host_chunk_render_and_rate","host_chunk_after"):assert int(b[k+"_calls"])==chunks
            for j in full:
                b=q[j];n=24*block//16
                assert int(b["aggregate_mirror16_route_calls"])==int(b["aggregate_pwm16_route_calls"])==n
                for stage in ("aggregate_prepare_nested","aggregate_tick_nested","aggregate_output_nested"):assert int(b[stage+"_calls"])==(2*n if mode==4 else 0)
                assert int(b["aggregate_event_nested_calls"])==int(b["aggregate_wrap_route_calls"])+int(b["aggregate_split_route_calls"])
                assert (int(b["aggregate_event_nested_calls"])>0)==(mode==4)
                for stage in ("noise_generate","noise_age","filter_age","gain_age","local_drive","post_vca"):assert int(b[stage+"_calls"])==n,(host,sc,stage,b)
            ff=[q[j] for j in full]
            ns=[k for k in q[0] if k.endswith("_ns")]
            cs=[k for k in q[0] if k.endswith("_calls")]
            stages.append(dict(rate=host,scenario=sc,pass_number=i,profile_mode=mode,n=len(ff),
                 **{k:float(np.median([int(b[k]) for b in ff])) for k in ns},
                 **{k:sum(int(b[k]) for b in ff) for k in cs}))
        save("callbacks.csv",callbacks);save("parity.csv",parity);save("timing-groups.csv",groups)
        if stages:save("stage-full-groups.csv",stages)
        print(host,mode,i,"actual four cases exact PCM",flush=True)
    folder,log,cb=run(host,0,"separate-count",True)
    for sc in cases:
        for r in [r for r in expected_counts if int(r["rate"])==host and int(r["scenario"])==sc]:
            line=f'{r["category"]},{sc},{r["values"]}'
            assert line in log.splitlines(),line
            coverage.append(dict(rate=host,scenario=sc,category=r["category"],values=r["values"]))
        r=next(r for r in expected_pitch if int(r["rate"])==host and int(r["scenario"])==sc)
        line="QA_PITCH_COUNTS,"+str(sc)+","+",".join(r[k] for k in ("pitch_diff","shared","prepared","unknown_gate","qualified"))
        assert line in log.splitlines(),line
        coverage.append(dict(rate=host,scenario=sc,category="QA_PITCH_COUNTS",values=line.split(",",2)[2]))
    save("count-coverage.csv",coverage)
assert len(parity)==48 and len(stages)==32
(out/"report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),callbacks=callbacks,parity=parity,groups=groups,stages=stages,coverage=coverage,limitations=["V research only, targeted 4 original fixtures (full 6s), no production change. Mode0 unclocked branch instrumented build, mode3 rotating 1/16 frame clocks, mode4 also nested aggregate event deposition. Clocks perturb outer clocks; sampled nonadditive, not thread CPU. No release or complete regression/factory/DAW claim."]),indent=2))
print("V independent sampled stage profile and exact count/PCM gate passed; research only.")
