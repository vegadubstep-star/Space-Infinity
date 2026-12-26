"""Actual 4x full processor pad quick elimination, not an installer or beta gate."""
import csv, hashlib, json, os, pathlib, platform, subprocess, wave, statistics
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/pad-note-tiles").resolve()
out.mkdir(parents=True,exist_ok=True)
env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
data=[]; hashes=[]; raw=[]
def one(i,mode,count=False):
    p=out/f"pass{i}-mode{mode}";p.mkdir(exist_ok=True)
    cmd=[str(exe[0]),"--pad-stack-quick-0928",str(p),str(mode)]
    if count:cmd.append("count")
    with (p/"native.log").open("w",encoding="utf-8") as log:
        result=subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT,env=env)
    print((p/"native.log").read_text(encoding="utf-8",errors="replace"),flush=True)
    result.check_returncode()
    rows=list(csv.DictReader((p/"summary.csv").open()))
    assert len(rows)==6
    for r in rows:
        case=int(r["case"])
        assert int(r["mode"])==mode
        for k in ("new_calls","new_bytes","delete_calls"):assert int(r[k])==0
        assert int(r["peak_active"])==24 and int(r["peak_released"])>=16
        trace=list(csv.DictReader((p/f"pad-{case}-trace.csv").open()))
        assert len(trace)==int(r["callbacks"])
        full=[x for x in trace if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0]
        assert len(full)==int(r["full_no_midi"]) and len(full)>10
        assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in full)==int(r["full_misses"])
        assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in trace)==int(r["misses"])
        rr={**r,"pass":i,"count":count};data.append(rr)
        with wave.open(str(p/f"pad-{case}.wav"),"rb") as w:
            fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
            sha=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
        hashes.append({"case":case,"pass":i,"mode":mode,"count":count,"format":fmt,"pcm":sha,"float":(p/f"pad-{case}-float-sha.txt").read_text().strip(),"input":(p/f"pad-{case}-input.txt").read_text()})
        raw.append((i,mode,case,count,trace))
# A/B/B/A: same binary, prior exact frame-bank versus independent-note tile.
# One independent count pass qualifies actual tile and full16 selection.
for i,mode in enumerate((7,15,15,7)):one(i,mode)
one(4,15,True)
parity=[]
for case in range(6):
    h=[x for x in hashes if x["case"]==case];ref=h[0]
    for x in h:
        parity.append({**x,"exact":all(ref[k]==x[k] for k in ("format","pcm","float","input"))})
routes=[x for x in data if x["count"]]
coverage={k:sum(int(x[k]) for x in routes) for k in ("physical_cached","physical_dynamic","physical_warp","custom_cached","custom_dynamic","custom_warp","legacy_raw","legacy_custom","legacy_band","frame_groups","note_tiles","tile_frames","tile_note_samples","tile_full_frames","tile_fallback_frames","tile_invariant_failures")}
prior=json.loads(pathlib.Path("docs/pad-frame-bank-51882072439/report.json").read_text())["parity"]
prior_comparisons=[]
for x in hashes:
    old=next(y for y in prior if y["case"]==x["case"] and y["mode"]==7 and not y["count"])
    prior_comparisons.append({"case":x["case"],"pass":x["pass"],"mode":x["mode"],"exact":all(x[k]==old[k] for k in ("format","pcm","float","input")),"input_exact":x["input"]==old["input"]})
summary=[]
for case in range(6):
    for mode in (7,15):
        traces=[x for i,m,c,count,t in raw if c==case and m==mode and not count for x in t]
        d=float(traces[0]["deadline_ms"])
        for group,t in (("all",traces),("full24-16-nomidi",[x for x in traces if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0])):
            s=sorted(float(x["milliseconds"]) for x in t)
            q=lambda p:s[min(len(s)-1,int(__import__("math").ceil(p*len(s)))-1)]
            summary.append({"case":case,"mode":mode,"group":group,"callbacks":len(s),"mean":statistics.mean(s),"p50":q(.5),"p95":q(.95),"p99":q(.99),"p999":q(.999),"max":s[-1],"deadline":d,"p999_slack":d-q(.999),"worst_slack":d-s[-1],"misses":sum(x>d for x in s)})
for name,items in (("pass-summary.csv",data),("pooled-summary.csv",summary)):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(items[0]));w.writeheader();w.writerows(items)
report={"notice":"Actual quick pad candidate elimination only. Not beta/full gates, not installer, no DAW listening. Exact full 4x, stress overrides, truncated 3.2s render; no adaptive quiet-tail pressure budget in any mode.","platform":platform.platform(),"processor":platform.processor(),"modes":{"7":"previous exact 4x frame bank","15":"serial independent-note tiles with original full-rate scalar note continuation"},"coverage":coverage,"parity":parity,"prior_comparisons":prior_comparisons,"summary":summary}
(out/"report.json").write_text(json.dumps(report,indent=2))
print("Actual pad quick results:",json.dumps({"coverage":coverage,"exact":sum(x["exact"] for x in parity),"total":len(parity),"summary":summary}),flush=True)
assert coverage["tile_full_frames"]>0,"actual full-overlap independent-note route not measured"
assert all(int(x["tile_invariant_failures"])==0 for x in data),"tile owner/retirement/output invariant failed"
assert all(int(x["note_tiles"])>0 and int(x["tile_note_samples"])>=4*int(x["tile_frames"]) for x in routes),"tile selection absent in a real pad case"
assert all(int(x["tile_full_frames"])>0 for x in routes),"full 24/16 tile coverage absent in a real pad case"
assert all(x["input_exact"] for x in prior_comparisons),"prior factory input mismatch"
assert all(x["exact"] for x in prior_comparisons),"prior exact candidate output mismatch; investigate compiler/runner/structural change"
# Don't accept unexpected changes. No requirement that PCM equality prove subjective quality or deadline stability.
assert all(x["exact"] for x in parity),"same-rate host float/audio/input parity failure"
