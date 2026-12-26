"""Same binary exact 4x owned-note full common route specialization and shared reads.
Actual factory processor, no preview/release gate, no installer.
"""
import csv, hashlib, json, math, os, pathlib, platform, statistics, subprocess, wave
import numpy as np
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/pad-specialized").resolve();out.mkdir(parents=True,exist_ok=True)
env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
prior_report=json.loads(pathlib.Path("docs/pad-pinned-51918475282/report.json").read_text())
prior=prior_report["parity"]
data=[]; hashes=[]; raw=[]
def one(i,mode,count=False):
    p=out/f"pass{i}-mode{mode}";p.mkdir(exist_ok=True)
    cmd=[str(exe[0]),"--pad-stack-quick-0928",str(p),str(mode)]
    if count:cmd.append("count")
    with (p/"native.log").open("w",encoding="utf-8") as log:
        result=subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT,env=env)
    print((p/"native.log").read_text(encoding="utf-8",errors="replace"),flush=True)
    result.check_returncode()
    rows=list(csv.DictReader((p/"summary.csv").open()));assert len(rows)==6
    for r in rows:
        case=int(r["case"]);assert int(r["mode"])==mode
        assert all(int(r[k])==0 for k in ("new_calls","new_bytes","delete_calls","worker_new","worker_bytes","worker_delete","tile_invariant_failures","packet_restarts"))
        assert int(r["peak_active"])==24 and int(r["peak_released"])>=16
        trace=list(csv.DictReader((p/f"pad-{case}-trace.csv").open()))
        assert len(trace)==int(r["callbacks"]) and [int(x["index"]) for x in trace]==list(range(len(trace)))
        full=[x for x in trace if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0]
        assert len(full)==int(r["full_no_midi"]) and len(full)>10
        assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in full)==int(r["full_misses"])
        assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in trace)==int(r["misses"])
        with wave.open(str(p/f"pad-{case}.wav"),"rb") as w:
            fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
            pcm=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
        fp=p/f"pad-{case}-host.f32"
        fsha=hashlib.sha256(fp.read_bytes()).hexdigest()
        assert fsha==(p/f"pad-{case}-float-sha.txt").read_text().strip()
        assert fp.stat().st_size==fmt[1]*fmt[3]*4
        h={"case":case,"pass":i,"mode":mode,"count":count,"format":fmt,"pcm":pcm,"float":fsha,
           "input":(p/f"pad-{case}-input.txt").read_text(),
           "phase_control":(p/f"pad-{case}-phase-control-hash.txt").read_text().strip()}
        old=next(y for y in prior if y["case"]==case and y["mode"]==3327 and not y["count"])
        assert h["input"]==old["input"] and h["format"]==old["format"] and h["phase_control"]==old["phase_control"]
        if mode!=15615:assert all(h[k]==old[k] for k in ("format","pcm","float","input")),("exact prior 4x PCM failed",i,mode,case,h,old)
        rr={**r,"pass":i,"count":count};data.append(rr); hashes.append(h);raw.append((mode,case,count,trace))
        a,b=int(float(r["wave_a"])),int(float(r["wave_b"]));b=a if b==0 else b-1
        custom=a==30 or b==30
        owned=all(0<=x<=51 for x in (a,b)) and 0<=int(r["filter_selection"])<7
        rr["internal_wave_a"]=a;rr["internal_wave_b"]=b;rr["owned_eligible"]=owned;rr["custom"]=custom
        assert owned
        assert int(r["owned_tiles"])>0 and int(r["owned_full_frames"])>0
        assert int(r["worker_done"])>0 and int(r["worker_threads"])>0
        assert int(r["accepted"])==int(r["caller_claimed"])+int(r["worker_done"])
        assert int(r["duplicates"])==int(r["worker_cancelled"])
        assert int(r["wide_tiles"])>0 and int(r["wide_full_frames"])>0
        assert int(r["compact_tiles"])>0 and int(r["compact_full_frames"])>0
        if custom:
            assert int(r["custom_wide_tiles"])>0 and int(r["pinned_tiles"])>0
            assert int(r["pinned_tiles"])<=int(r["custom_wide_tiles"])<=int(r["wide_tiles"])
        else:assert int(r["custom_wide_tiles"])==int(r["pinned_tiles"])==0
        if mode!=3327:
            assert int(r["special_tiles"])>0 and int(r["special_full_frames"])>0,(case,r)
            assert int(r["special_tiles"])<=int(r["compact_tiles"])
            assert int(r["special_full_frames"])<=int(r["compact_full_frames"])
            assert int(r["special_sparse_tiles"])<=int(r["special_tiles"])
            if case==0:assert int(r["special_sparse_tiles"])>0,("held saw sparse-eligible tile not observed",r)
        else:assert all(int(r[k])==0 for k in ("special_tiles","special_full_frames","special_read_prepared","special_read_hits","special_read_misses","special_sparse_tiles"))
        assert int(r["packed_phase_mismatch"])==0
        if mode!=15615:assert all(float(r[k])==0 for k in ("packed_arms","packed_stacks","blend_error_power","blend_ref_power","blend_max_error"))
        assert all(int(r[k])==0 for k in ("packet_jobs","packet_samples","source_jobs","source_evaluated","source_interpolated","source_full_samples","source_rejected"))
# Paired old pinned/compact versus new whole-note specialization, plus count.
for i,mode in enumerate((3327,7423,15615,15615,7423,3327)):one(i,mode)
one(6,7423,True)
one(7,15615,True)
parity=[]
for case in range(6):
    h=[x for x in hashes if x["case"]==case]; ref=h[0]
    for x in h:
        mode_ref=next(y for y in h if y["mode"]==x["mode"])
        same=all(mode_ref[k]==x[k] for k in ("format","pcm","float","input","phase_control"))
        phase=x["phase_control"]==ref["phase_control"]
        assert same and phase,("actual repeat / phase-control mismatch",case,x)
        parity.append({**x,"exact_4x":all(ref[k]==x[k] for k in ("format","pcm","float","input")),"repeat_exact":same,"phase_control_exact":phase})
# Actual original table-route and note sample counts. Prior reference
# has the same input and full audio; owned tile shape can differ.
source_keys=("physical_cached","physical_dynamic","physical_warp","custom_cached","custom_dynamic","custom_warp","legacy_raw","legacy_custom","legacy_band")
coverage={}
for mode in (7423,15615):
    rs=[x for x in data if x["count"] and int(x["mode"])==mode]
    cv={k:sum(int(x[k]) for x in rs) for k in (*source_keys,"tile_frames","tile_note_samples","tile_full_frames","tile_fallback_frames","compact_tiles","custom_wide_tiles","pinned_tiles","compact_full_frames","special_tiles","special_full_frames","special_read_prepared","special_read_hits","special_read_misses","packed_arms","packed_stacks","packed_phase_mismatch","special_sparse_tiles")}
    assert all(cv[k]==prior_report["coverage"][k] for k in (*source_keys,"tile_frames","tile_note_samples","tile_full_frames","tile_fallback_frames"))
    assert all(cv[k]>0 for k in ("compact_tiles","custom_wide_tiles","pinned_tiles","compact_full_frames","special_tiles","special_full_frames","special_read_prepared","special_read_hits"))
    coverage[str(mode)]=cv
def db_ratio(a,b):
    return -999. if a==0 else 10*math.log10(max(a,1e-300)/max(b,1e-300))
quality=[]
for case in range(6):
    rate=next(h["format"][0] for h in hashes if h["case"]==case)
    a=np.fromfile(out/"pass0-mode3327"/f"pad-{case}-host.f32",dtype="<f4").astype(np.float64).reshape(-1,2)
    b=np.fromfile(out/"pass2-mode15615"/f"pad-{case}-host.f32",dtype="<f4").astype(np.float64).reshape(-1,2)
    assert a.shape==b.shape and np.isfinite(a).all() and np.isfinite(b).all()
    d=b-a
    source=next(r for r in data if r["count"] and int(r["mode"])==15615 and int(r["case"])==case)
    source_db=db_ratio(float(source["blend_error_power"]),float(source["blend_ref_power"]))
    host_db=db_ratio(float(np.sum(d*d)),float(np.sum(a*a)))
    step=float(np.max(np.abs(np.diff(b,axis=0)))-np.max(np.abs(np.diff(a,axis=0))))
    mono=db_ratio(float(np.sum(np.mean(b,axis=1)**2)),float(np.sum(np.mean(a,axis=1)**2)))
    rms=db_ratio(float(np.sum(b*b)),float(np.sum(a*a)))
    corr=float(np.corrcoef(b.T)[0,1]-np.corrcoef(a.T)[0,1])
    fw=np.hanning(len(a))[:,None];fa=np.fft.rfft(fw*a,axis=0);fd=np.fft.rfft(fw*d,axis=0)
    freqs=np.fft.rfftfreq(len(a),1/rate)
    bands={}
    for lo,hi in ((20,200),(200,2000),(2000,8000),(8000,16000),(16000,20000)):
        band=(freqs>=lo)&(freqs<hi)
        bands[f"{lo}-{hi}"]=db_ratio(float(np.sum(abs(fd[band])**2)),float(np.sum(abs(fa[band])**2)))
    quality.append({"case":case,"packed_arms":int(source["packed_arms"]),"packed_stacks":int(source["packed_stacks"]),
                    "source_relative_db":source_db,"source_max_abs":float(source["blend_max_error"]),
                    "host_relative_db":host_db,"host_max_abs":float(np.max(abs(d))),"max_step_increase":step,
                    "mono_delta_db":mono,"rms_delta_db":rms,"correlation_delta":corr,"band_error_db":bands,
                    "illustrative_screen":source_db<=-100 and float(source["blend_max_error"])<=1e-5 and host_db<=-90 and float(np.max(abs(d)))<=1e-4 and step<=1e-5 and abs(mono)<=.001 and abs(rms)<=.001 and abs(corr)<=1e-5})
# Illustrative numerical screen only, not audible, full quality or release gates.
summary=[]
for case in range(6):
    for mode in (3327,7423,15615):
        traces=[x for m,c,count,t in raw if c==case and m==mode and not count for x in t]
        d=float(traces[0]["deadline_ms"])
        for group,t in (("all",traces),("full24-16-nomidi",[x for x in traces if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0])):
            s=sorted(float(x["milliseconds"]) for x in t);q=lambda p:s[min(len(s)-1,math.ceil(p*len(s))-1)]
            summary.append({"case":case,"mode":mode,"group":group,"callbacks":len(s),"mean":statistics.mean(s),"p50":q(.5),"p95":q(.95),"p99":q(.99),"p999":q(.999),"max":s[-1],"deadline":d,"p999_slack":d-q(.999),"worst_slack":d-s[-1],"misses":sum(x>d for x in s)})
for name,items in (("pass-summary.csv",data),("pooled-summary.csv",summary)):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(items[0]));w.writeheader();w.writerows(items)
report={"notice":"Research only, exact 4x common-route specialized full owned note and immutable shared table descriptors; optional held-scan packed interpolation reassociation is approximate, not sound equivalence. Actual 3.2s six pad stress overrides, not full tail/2/4note/119 audits, installer or DAW; worker/multi-instance safety not established.",
        "platform":platform.platform(),"processor":platform.processor(),"coverage":coverage,"parity":parity,"summary":summary,"quality":quality}
(out/"report.json").write_text(json.dumps(report,indent=2))
print("Actual specialized full-note metrics:",json.dumps({"coverage":coverage,"summary":summary}),flush=True)
