"""Profile the actual verified G experiment at both host rates.
No DSP change, same nine actual full overlap fixtures. Clocks are diagnostic.
"""
import csv, hashlib, json, os, pathlib, platform, re, subprocess, wave
import numpy as np
def validate_chunk_coverage(r,host,block,mode,sc):
    # Processor may split a flex-assigned host block into 64-sample chunks.
    # Independent counts at callsite/render entry/sample loop prove coverage.
    chunks=int(r["host_chunks"])
    expected_sampled=block//16 if mode>=3 else 0
    assert chunks in (1,block//64),(host,mode,sc,r)
    assert int(r["host_total_calls"])==1,(host,mode,sc,r)
    assert int(r["rendered_frames"])==block and int(r["sampled_frames"])==expected_sampled,(host,mode,sc,r)
    for stage in ("render_setup","sample_loop","render_after"):
        assert int(r[stage+"_calls"])==chunks,(host,mode,sc,stage,r)

exe=[p.resolve() for p in pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts").rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/warp-aggregate-stage").resolve();out.mkdir(parents=True,exist_ok=True)
print("QA machine",platform.platform(),platform.processor(),flush=True)
def read(p):
    with p.open(newline="") as f:return list(csv.DictReader(f))
def save(name,rows):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
cases={44,46,47,48,49,50,51,52,53}
reference={(int(r['rate']),int(r['scenario'])):r['pass1_G'] for r in read(pathlib.Path('docs/warp-amp-51712584173/parity.csv'))}
assert len(reference)==18
summary=[];callbacks=[];allGroups=[];parity=[];pcm={}
for host in (48000,96000):
    block=host//375;deadline=1000.*block/host
    for repeat,mode in enumerate((1,3,4,4,3,1)):
        folder=out/f"{host}-pass{repeat}-mode{mode}";folder.mkdir()
        env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
        env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1",
            INFINITY_QA_WARP_CONTINUITY_SUITE="1",INFINITY_QA_WARP_PARTIAL_SUITE="1",
            INFINITY_QA_WARP_CONTROL_SLEW="1",INFINITY_CLEAN_WARP_SUITE="1",INFINITY_CLEAN_WARP_PROBE="1",
            INFINITY_CLEAN_WARP_OPT="1",INFINITY_LEGACY_DEPENDENCIES="1",
            INFINITY_QA_FINE_DEPENDENCIES="1",INFINITY_STAGE_PROFILE=str(mode),
            INFINITY_QA_WARP_AGGREGATE="1",INFINITY_QA_WARP_AGGREGATE_CANDIDATE="1",
            INFINITY_QA_AMP_SUITE="1",INFINITY_QA_AMP_DEPENDENCIES="1")
        if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
        with (folder/"native-run.log").open("w",encoding="utf8") as log:
            result=subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"1"],env=env,stdout=log,stderr=subprocess.STDOUT)
        if result.returncode:
            print((folder/"native-run.log").read_text(errors="replace")[-12000:]);result.check_returncode()
        log=(folder/"native-run.log").read_text()
        agg=re.findall(r"QA_AGGREGATE_MODE,(\d+),(\d+),(\d+)",log)
        assert len(agg)==9 and {int(x[0]) for x in agg}==cases and all(x[1:]==("1","32") for x in agg),agg
        lat=re.findall(r"QA_WARP_LATENCY,(\d+),(\d+),(\d+)",log)
        assert len(lat)==9 and {int(x[0]) for x in lat}==cases and all(x[1:]==(str(host),str(109 if host==48000 else 157)) for x in lat),lat
        amp=re.findall(r"QA_AMP_DEPENDENCIES,(\d+),(\d+)",log)
        assert len(amp)==9 and {int(x[0]) for x in amp}==cases and all(x[1]=="1" for x in amp),amp
        rows=read(folder/"callbacks.csv")
        assert len(rows)==9 and {int(r["scenario"]) for r in rows}==cases
        assert sum(int(r["callbacks"]) for r in rows)==20250
        for r in rows:
            sc=int(r["scenario"])
            for k,v in dict(rate=host,block=block,voices=16,notes=8,callbacks=2250,peak_active=24,peak_released=16,
               final_active=24,final_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():
                assert int(r[k])==v,(host,mode,sc,k,r)
            callbacks.append(dict(pass_number=repeat,profile_mode=mode,**r))
            # Clocks must not alter the same binary's signal.
            wav=folder/f"render-0-8-{sc}.wav"
            with wave.open(str(wav),"rb") as f:
                fmt=(f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())
                assert fmt==(host,2,3,host*6)
                digest=hashlib.sha256(f.readframes(f.getnframes())).hexdigest()
            key=(host,sc)
            if key in pcm:
                assert digest==pcm[key],(host,sc,mode,repeat,digest,pcm[key])
                wav.unlink() # verified duplicate; retain the first actual recording
            else:pcm[key]=digest
            parity.append(dict(rate=host,scenario=sc,pass_number=repeat,profile_mode=mode,pcm_sha256=digest, prior_G_sha256=reference[key], exact_prior_G=digest==reference[key]))
        stats=[]
        for sc in sorted(cases):
            files=list(folder.glob(f"stage-callback-trace-{host}-{block}-16-8-{sc}-0-*.csv"));assert len(files)==1,files
            records=read(files[0]);assert len(records)==2250
            rawfiles=list(folder.glob(f"callback-trace-{host}-{block}-16-8-{sc}-0-*.csv"));assert len(rawfiles)==1,rawfiles
            raw=read(rawfiles[0]);assert len(raw)==2250
            for i,(r,a) in enumerate(zip(records,raw)):
                assert int(r["index"])==int(a["index"])==i
                for k in ("active","released","midi_events","thread_cycles"):assert int(r[k])==int(a[k]),(host,sc,k,r,a)
                assert float(r["wall_ms"])==float(a["milliseconds"]) and float(r["deadline_ms"])==float(a["deadline_ms"]),(host,sc,r,a)
                validate_chunk_coverage(r,host,block,mode,sc)
            keys=[k for k in records[0] if k.endswith("_ns")]
            rkeys=[k for k in records[0] if k.endswith("_route_calls")]
            ckeys=[k for k in records[0] if k.endswith("_calls") and k not in rkeys]
            grouped={}
            for r in records:grouped.setdefault((r["active"],r["released"],r["midi_events"]),[]).append(r)
            full=grouped[("24","16","0")];assert len(full)==2111,(host,mode,sc,len(full))
            for r in full:
                expected=24*block//16 if mode>=3 else 0
                assert int(r["aggregate_mirror16_route_calls"])==int(r["aggregate_pwm16_route_calls"])==expected,(host,mode,sc,r)
                n=expected*2 if mode==4 else 0
                for label in ("prepare","tick","output"):
                    assert int(r[f"aggregate_{label}_nested_calls"])==n,(host,mode,sc,label,r)
                events=int(r["aggregate_wrap_route_calls"])+int(r["aggregate_split_route_calls"])
                assert int(r["aggregate_event_nested_calls"])==events and (mode==4 or events==0)
                if mode==4:assert events>0,(host,sc,r)
                if mode>=3 and sc==51:
                    assert int(r["prepared_tail_release_route_calls"])==16*block//16
                    assert int(r["prepared_curved_release_route_calls"])==0
                elif mode>=3 and sc==53:
                    assert int(r["prepared_curved_release_route_calls"])==16*block//16
                    assert int(r["prepared_tail_release_route_calls"])==0
                else:
                    assert int(r["prepared_tail_release_route_calls"])==int(r["prepared_curved_release_route_calls"])==0
                if sc not in (51,53) or mode==1:assert int(r["prepared_decay_route_calls"])==0
            if mode>=3 and sc in (51,53):assert sum(int(r["prepared_decay_route_calls"]) for r in full)>1000
            for group,data in grouped.items():
                if len(data)<3:continue
                wall=np.array([float(r["wall_ms"]) for r in data])
                worst=max(data,key=lambda r:float(r["wall_ms"]))
                med={k:float(np.median([int(r[k]) for r in data])) for k in keys}
                routes={k:sum(int(r[k]) for r in data) for k in rkeys}
                calls={k:sum(int(r[k]) for r in data) for k in ckeys}
                rec=dict(rate=host,scenario=sc,pass_number=repeat,profile_mode=mode,active=int(group[0]),released=int(group[1]),midi_events=int(group[2]),n=len(data),
                    mean_ms=float(wall.mean()),p50_ms=float(np.percentile(wall,50)),p95_ms=float(np.percentile(wall,95)),p99_ms=float(np.percentile(wall,99)),
                    p999_ms=float(np.percentile(wall,99.9)),max_ms=float(wall.max()),p999_slack_ms=float(deadline-np.percentile(wall,99.9)),worst_slack_ms=float(deadline-wall.max()),
                    misses=int((wall>deadline).sum()),median_raw_cycles=float(np.median([float(r["thread_cycles"]) for r in data])))
                rec.update(host_chunks_total=sum(int(r["host_chunks"]) for r in data),
                    rendered_frames_total=sum(int(r["rendered_frames"]) for r in data),
                    sampled_frames_total=sum(int(r["sampled_frames"]) for r in data))
                allGroups.append(dict(**rec,**med,**routes,**calls))
                stats.append(dict(**rec,median_stage_ns=med,route_calls=routes,stage_calls=calls,worst_callback=worst))
        summary.append(dict(rate=host,pass_number=repeat,profile_mode=mode,callbacks=20250,cases=rows,stage_groups=stats))
        print(f"Profile {host} pass {repeat} mode {mode}: 20250 callbacks, {sum(int(r['misses']) for r in rows)} instrumented misses",flush=True)
        save("callbacks.csv",callbacks);save("stage-groups.csv",allGroups);save("parity.csv",parity)
        (out/"stage-report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),passes=summary,
          limitations=["Separate research only, not release timing. Profile G experimental native aggregate event sources unchanged.",
          "Mode 1 includes full host/render clocks; mode 3 rotating sampled internal frame 1/16 and detailed note and nested stack timers.",
          "Mode 4 adds aggregate prepare/tick/output and nested actual wrap/split event deposition clocks. Nested event clocks may materially perturb the outer clock.",
          "Inner clocks perturb outer clocks; nested medians nonadditive, do not extrapolate sampled times as exact whole callback CPU.",
          "Raw cycles not thread CPU or scheduler attribution. Identical PCM across same-machine clocked modes must pass. Duplicate recordings removed only after verified hash.",
          "No complete regression or preset audit repeated on the same QA-only DSP, no release, actual DAW or listening claim."]),indent=2))
assert len(parity)==108 and len(pcm)==18 and len(summary)==12
assert all(x["exact_prior_G"] for x in parity), "prior actual G PCM mismatch; inspect before interpreting"
print("Exact clocked PCM and all nested stage coverage passed; research only.")
