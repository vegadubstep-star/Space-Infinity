"""Actual 4x full processor pad quick elimination, not an installer or beta gate."""
import csv, hashlib, json, os, pathlib, platform, subprocess, wave, statistics
import numpy as np
from gin_semantic_input_0928 import checked_input
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/gin-prefix-actual").resolve()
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
        assert all(int(x["index"])==i for i,x in enumerate(trace))
        full=[x for x in trace if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0]
        assert len(full)==int(r["full_no_midi"]) and len(full)>10
        assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in full)==int(r["full_misses"])
        assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in trace)==int(r["misses"])
        rr={**r,"pass":i,"count":count};data.append(rr)
        with wave.open(str(p/f"pad-{case}.wav"),"rb") as w:
            fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
            sha=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
        f=(p/f"pad-{case}-host.f32").read_bytes()
        assert len(f)==fmt[3]*8 and hashlib.sha256(f).hexdigest()==(p/f"pad-{case}-float-sha.txt").read_text().strip()
        assert fmt[1:3]==[2,3] and np.isfinite(np.frombuffer(f,dtype="<f4")).all()
        identity=checked_input(p,case)
        # The original raw hashes remain in the report; only the source-audited
        # generated UI slot IDs are canonicalized, not audio or parameter values.
        inp={k:identity[k] for k in ("key","name","factory_sha","scan_routes","semantic_sha")}
        hashes.append({"case":case,"pass":i,"mode":mode,"count":count,"format":fmt,"pcm":sha,"float":(p/f"pad-{case}-float-sha.txt").read_text().strip(),"input":inp,"input_evidence":identity})
        raw.append((i,mode,case,count,trace))
# Mirrored four-way comparison, then independent count passes.
for i,mode in enumerate((63,79,71,87,87,71,79,63)):one(i,mode)
one(8,63,True)
one(9,79,True)
one(10,71,True)
one(11,87,True)
parity=[];quality=[];coverage=[]
for case in range(6):
    h=[x for x in hashes if x["case"]==case]
    reference=next(x for x in h if x["mode"]==63)
    bounded={m:next(x for x in h if x["mode"]==m) for m in (71,87)}
    for x in h:
        ref=bounded[71] if x["mode"] in (71,87) else reference
        parity.append({**x,"exact":all(ref[k]==x[k] for k in ("format","pcm","float","input")),"input_exact":reference["input"]==x["input"],"raw_state_exact":reference["input_evidence"]["loaded_raw_sha"]==x["input_evidence"]["loaded_raw_sha"]})
    for r in [r for r in data if int(r["case"])==case]:
        calls,taps,simd,fallback,groups,partial=[int(r[k]) for k in ("gin_calls","gin_tap_samples","gin_simd","gin_fallback","gin_cohort_groups","gin_cohort_reject")]
        mode=int(r["mode"])
        melt,tail=[int(r[k]) for k in ("gin_melt_ages","gin_tail_groups")]
        ok=calls>0 and taps==8*calls and simd==calls and fallback==0 and groups>0
        ok=ok and tail>0 and (case not in (3,5) or melt>0)
        tile_calls,tile_ages,invariant_failures,full_ages=[int(r[k]) for k in ("gin_tile_calls","gin_tile_note_ages","gin_tile_invariant_failures","gin_tile_full_ages")]
        prefix_ages=int(r["gin_prefix_note_ages"])
        prof={k:int(r[k]) for k in ("gin_profile_prefix_ns","gin_profile_source_ns","gin_profile_ab_rest_ns","gin_profile_primary_ns","gin_profile_tail_post_ns","gin_profile_group_ages")}
        ok=ok and invariant_failures==0 and tile_calls>0 and tile_ages>0 and full_ages>0
        ok=ok and (prefix_ages==tile_ages if mode in (79,87) else prefix_ages==0)
        ok=ok and (all(v>0 for v in prof.values()) if r["count"] else all(v==0 for v in prof.values()))
        coverage.append({"case":case,"mode":mode,"pass":r["pass"],"calls":calls,"taps":taps,"simd_note_calls":simd,"unsupported_source":fallback,"cohort_osc_groups":groups,"partial_or_rejected_osc_groups":partial,"cohort_note_fraction":groups*8/calls,"melt_ages":melt,"tail_groups":tail,"tail_note_fraction":tail*16/calls,"tile_calls":tile_calls,"tile_note_ages":tile_ages,"tile_invariant_failures":invariant_failures,"tile_full_24_16_internal_ages":full_ages,"prefix_note_ages":prefix_ages,"sampled_profile":prof,"pass_coverage":bool(ok)})
    def read(x):
        return np.fromfile(out/f"pass{x['pass']}-mode{x['mode']}"/f"pad-{case}-host.f32",dtype="<f4").astype(np.float64).reshape(-1,2)
    for m in (71,87):
        a,b=read(reference),read(bounded[m])
        def metrics(y):
            return {"peak":float(np.max(np.abs(y))),"rms":float(np.sqrt(np.mean(y*y))),"mono_rms":float(np.sqrt(np.mean(np.mean(y,axis=1)**2))),"corr":float(np.corrcoef(y.T)[0,1]),"max_step":float(np.max(np.abs(np.diff(y,axis=0))))}
        def db(x):return 20*np.log10(max(1e-30,x))
        err=b-a;am,bm=metrics(a),metrics(b)
        relative=float(db(np.linalg.norm(err)/max(1e-30,np.linalg.norm(a))))
        max_abs=float(np.max(np.abs(err)));step=float(np.max(np.abs(np.diff(err,axis=0))))
        rms_delta=float(db(bm["rms"]/max(1e-30,am["rms"])));mono_delta=float(db(bm["mono_rms"]/max(1e-30,am["mono_rms"])))
        corr_delta=abs(bm["corr"]-am["corr"])
        # Windowed energy by audible band, reported even for near-floor bands.
        freq=np.fft.rfftfreq(len(a),1/reference["format"][0]);w=np.hanning(len(a))[:,None]
        spec0=np.fft.rfft(a*w,axis=0);spec1=np.fft.rfft(b*w,axis=0)
        bands=[]
        for lo,hi in ((20,120),(120,500),(500,2000),(2000,8000),(8000,16000),(16000,20000)):
            mask=(freq>=lo)&(freq<hi);r=np.linalg.norm(spec0[mask]);e=np.linalg.norm((spec1-spec0)[mask]);v=np.linalg.norm(spec1[mask])
            bands.append({"lo":lo,"hi":hi,"relative_error_db":float(db(e/max(1e-30,r))),"level_delta_db":float(db(v/max(1e-30,r))),"reference_energy_relative_db":float(db(r/max(1e-30,np.linalg.norm(spec0))))})
        screen=relative<=-85 and max_abs<=1e-4 and step<=1e-4 and abs(rms_delta)<=.001 and abs(mono_delta)<=.001 and corr_delta<=1e-4
        quality.append({"case":case,"mode":m,"reference":am,"bounded":bm,"relative_error_db":relative,"max_abs":max_abs,"max_error_step":step,"rms_delta_db":rms_delta,"mono_rms_delta_db":mono_delta,"corr_delta":corr_delta,"bands":bands,"illustrative_screen":bool(screen)})

summary=[]
for case in range(6):
    for mode in (63,71,79,87):
        traces=[x for i,m,c,count,t in raw if c==case and m==mode and not count for x in t]
        d=float(traces[0]["deadline_ms"])
        for group,t in (("all",traces),("full24-16-nomidi",[x for x in traces if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0])):
            s=sorted(float(x["milliseconds"]) for x in t)
            q=lambda p:s[min(len(s)-1,int(__import__("math").ceil(p*len(s)))-1)]
            summary.append({"case":case,"mode":mode,"group":group,"callbacks":len(s),"mean":statistics.mean(s),"p50":q(.5),"p95":q(.95),"p99":q(.99),"p999":q(.999),"max":s[-1],"deadline":d,"p999_slack":d-q(.999),"worst_slack":d-s[-1],"misses":sum(x>d for x in s)})
for name,items in (("pass-summary.csv",data),("pooled-summary.csv",summary)):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(items[0]));w.writeheader();w.writerows(items)
report={"notice":"Actual full4x serial note-cohort time tile reference vs note-major chronological prefix preparation. Exact63/79; separate bounded71/87 must also be exact. Count-only sampled stage profiles are attribution, not release timing. Variable source 1–8 direct differential; processor quick is full8x2 only. Same revoiced plain saw/square fixture with explicit scan-destination removals and controlled .35 melt in cases 3 and 5. Not legacy source or full tail/installer/DAW qualification.","platform":platform.platform(),"processor":platform.processor(),"coverage":coverage,"parity":parity,"quality":quality,"summary":summary}
(out/"report.json").write_text(json.dumps(report,indent=2))
assert all(x["input_exact"] and x["exact"] for x in parity),"new scalar/SIMD or repeat parity/input mismatch"
assert all(x["pass_coverage"] for x in coverage),"unsupported source fallback or SIMD coverage missing"
assert all(x["illustrative_screen"] for x in quality),"bounded numerical screen failed; reject this arm"
print("Actual source coverage, exact same-source parity and bounded numerical screen passed; deadline misses retained, not qualified release.",flush=True)
