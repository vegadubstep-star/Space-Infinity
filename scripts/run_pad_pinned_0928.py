"""Same binary exact 4x compact window and pinned custom source comparison.
Actual factory processor, no preview/release gate, no installer.
"""
import csv, hashlib, json, math, os, pathlib, platform, statistics, subprocess, wave
import numpy as np
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/pad-pinned").resolve();out.mkdir(parents=True,exist_ok=True)
env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
prior_report=json.loads(pathlib.Path("docs/pad-packet-51913062571/report.json").read_text())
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
        old=next(y for y in prior if y["case"]==case and y["mode"]==255 and not y["count"])
        assert h["input"]==old["input"] and h["format"]==old["format"] and h["phase_control"]==old["phase_control"]
        assert all(h[k]==old[k] for k in ("format","pcm","float","input")),("exact prior 4x PCM failed",i,mode,case,h,old)
        rr={**r,"pass":i,"count":count};data.append(rr); hashes.append(h);raw.append((mode,case,count,trace))
        a,b=int(float(r["wave_a"])),int(float(r["wave_b"]));b=a if b==0 else b-1
        custom=a==30 or b==30
        owned=all(0<=x<=51 for x in (a,b)) and (not custom or mode==3327) and 0<=int(r["filter_selection"])<7
        rr["internal_wave_a"]=a;rr["internal_wave_b"]=b;rr["owned_eligible"]=owned;rr["custom"]=custom
        if owned:
            assert int(r["owned_tiles"])>0 and int(r["owned_full_frames"])>0
            assert int(r["worker_done"])>0 and int(r["worker_threads"])>0
            assert int(r["accepted"])==int(r["caller_claimed"])+int(r["worker_done"])
            assert int(r["duplicates"])==int(r["worker_cancelled"])
            assert int(r["wide_tiles"])>0 and int(r["wide_full_frames"])>0
        else:
            assert int(r["owned_tiles"])==0 and int(r["unsupported_tiles"])>0
        if mode!=255 and owned:
            assert int(r["compact_tiles"])>0 and int(r["compact_full_frames"])>0
        else:assert int(r["compact_tiles"])==int(r["compact_full_frames"])==0
        if custom and mode==3327:
            assert int(r["custom_wide_tiles"])>0 and int(r["pinned_tiles"])>0
            assert int(r["pinned_tiles"])<=int(r["custom_wide_tiles"])<=int(r["wide_tiles"])
        else:assert int(r["custom_wide_tiles"])==int(r["pinned_tiles"])==0
        assert all(int(r[k])==0 for k in ("packet_jobs","packet_samples","source_jobs","source_evaluated","source_interpolated","source_full_samples","source_rejected"))
# Attribution first (compact only), then baseline/candidate ABBA and
# independent count pass. All output bit comparisons mandatory.
one(0,2303)
for i,mode in enumerate((255,3327,3327,255),1):one(i,mode)
one(5,3327,True)
# Compare phase/control history across all modes and repeated PCM within
# approximate mode (including independently instrumented shadow reference).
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
rs=[x for x in data if x["count"] and int(x["mode"])==3327]
coverage={k:sum(int(x[k]) for x in rs) for k in (*source_keys,"tile_frames","tile_note_samples","tile_full_frames","tile_fallback_frames","compact_tiles","custom_wide_tiles","pinned_tiles","compact_full_frames")}
assert all(coverage[k]==prior_report["coverage"]["511"][k] for k in source_keys)
assert all(coverage[k]>0 for k in ("compact_tiles","custom_wide_tiles","pinned_tiles","compact_full_frames"))
# Mode2303 is single compact attribution; 255/3327 are paired ABBA.
summary=[]
for case in range(6):
    for mode in (255,2303,3327):
        traces=[x for m,c,count,t in raw if c==case and m==mode and not count for x in t]
        d=float(traces[0]["deadline_ms"])
        for group,t in (("all",traces),("full24-16-nomidi",[x for x in traces if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0])):
            s=sorted(float(x["milliseconds"]) for x in t);q=lambda p:s[min(len(s)-1,math.ceil(p*len(s))-1)]
            summary.append({"case":case,"mode":mode,"group":group,"callbacks":len(s),"mean":statistics.mean(s),"p50":q(.5),"p95":q(.95),"p99":q(.99),"p999":q(.999),"max":s[-1],"deadline":d,"p999_slack":d-q(.999),"worst_slack":d-s[-1],"misses":sum(x>d for x in s)})
for name,items in (("pass-summary.csv",data),("pooled-summary.csv",summary)):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(items[0]));w.writeheader();w.writerows(items)
report={"notice":"Research only, exact 4x compact owned tile and custom immutable snapshot pin. Actual 3.2s six pad stress overrides, not full tail/2/4note/119 audits, installer or DAW; worker/multi-instance safety not established.",
        "platform":platform.platform(),"processor":platform.processor(),"coverage":coverage,"parity":parity,"summary":summary}
(out/"report.json").write_text(json.dumps(report,indent=2))
print("Actual pinned/compact metrics:",json.dumps({"coverage":coverage,"summary":summary}),flush=True)
