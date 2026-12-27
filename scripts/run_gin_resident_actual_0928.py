"""Actual 4x resident chronological original control comparison, diagnostic only."""
import csv, hashlib, json, os, pathlib, platform, subprocess, wave, statistics
import numpy as np
from gin_semantic_input_0928 import checked_input
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/gin-resident-actual").resolve()
out.mkdir(parents=True,exist_ok=True)
env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
data=[]; hashes=[]; raw=[]
factors={71:4,119:4}
# Independently verified actual mode71 raw reference prefixes from run 52020741805.
reference_prefixes={0: (141184, '38e2c62ebee366e7acb47819597d2daceb41f166b1c4e183809c05c87e73ceeb'), 1: (153600, '1b86a18dfbe3a62805f3b5bef539376a00b4d2ac909121deddb0d87c986b3bd9'), 2: (307200, 'b17e9e4e519fd25dddbd4a5a3f9d3527e463d0d67b1a32abedb675a1193f8c68'), 3: (153600, '04c7d7135efab6e47360a06ceec50babca95fdf74ff70f330b0da18a379986f8'), 4: (141312, 'b0b7dab28bd919dd5316bbd7984aad36e0b51d14f64e87cd60d69403b19793af'), 5: (307200, '13dc46a87fb0963f1347f004eef86f00f14ff5ecf6590976750724b3c28b32ba')}
prior_full={0: 'fe6093be8dbfef267b12b54dc399c5b28003354139f8cfb04b9e347479f27878', 1: 'adfd5c07dea60982af5045356522e4ddbb3ded041cd8a4fe177be8f77b230529', 2: '1027a4b42537d5ac0713ff8e04fa398c31c6536af22ad67f071bc6a90036056d', 3: '6ec6ca662ae88cb686a1110bcfc9c652c8043915dffed50c58de01a2e5938a9f', 4: 'd423d3232db5716308a9ed370d755b2e970a3a072452c44126eb000dc0adf657', 5: 'ceba636b17dcdb0507fd982d25098d70ba58908ee17fc6f99ec1f1d16e6f4687'}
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
        assert int(r["mode"])==mode and int(r["render_factor"])==factors[mode]
        for k in ("new_calls","new_bytes","delete_calls"):assert int(r[k])==0
        assert int(r["peak_active"])==24 and int(r["peak_released"])>=16
        trace=list(csv.DictReader((p/f"pad-{case}-trace.csv").open()))
        assert len(trace)==int(r["callbacks"])
        assert int(trace[-1]["active"])==int(r["final_active"]) and int(trace[-1]["released"])==int(r["final_released"])
        assert all(int(x["latency_samples"])>=0 for x in trace)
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
        prefix_exact=None
        if mode==71:
            n,expected=reference_prefixes[case]
            assert len(f)>=n*8
            prefix_exact=hashlib.sha256(f[:n*8]).hexdigest()==expected and hashlib.sha256(f).hexdigest()==prior_full[case]
        identity=checked_input(p,case)
        # The original raw hashes remain in the report; only the source-audited
        # generated UI slot IDs are canonicalized, not audio or parameter values.
        inp={k:identity[k] for k in ("key","name","factory_sha","scan_routes","semantic_sha")}
        hashes.append({"case":case,"pass":i,"mode":mode,"count":count,"format":fmt,"pcm":sha,"float":(p/f"pad-{case}-float-sha.txt").read_text().strip(),"input":inp,"input_evidence":identity,"prior_4x_prefix_exact":prefix_exact})
        raw.append((i,mode,case,count,trace))
# Mirrored same-binary 4x timing; profile sampled stages separately.
for i,mode in enumerate((71,119,119,71)):one(i,mode)
one(4,71,True)
one(5,119,True)
parity=[];quality=[];coverage=[]
for case in range(6):
    h=[x for x in hashes if x["case"]==case]
    reference=next(x for x in h if x["mode"]==71)
    same_rate={m:next(x for x in h if x["mode"]==m) for m in factors}
    for x in h:
        ref=same_rate[x["mode"]]
        lifecycle=lambda h:[(int(t["midi_events"]),int(t["active"]),int(t["released"]),int(t["latency_samples"])) for i,m,c,count,z in raw if i==h["pass"] and c==case for t in z]
        parity.append({**x,"repeat_lifecycle_exact":lifecycle(ref)==lifecycle(x),"reference_lifecycle_exact":lifecycle(reference)==lifecycle(x),"exact":all(ref[k]==x[k] for k in ("format","pcm","float","input")),"input_exact":reference["input"]==x["input"],"raw_state_exact":reference["input_evidence"]["loaded_raw_sha"]==x["input_evidence"]["loaded_raw_sha"]})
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
        ok=ok and prefix_ages==0
        packed,skipped,bad,full_packed=[int(r[k]) for k in ("gin_resident_groups","gin_resident_context_fallback","gin_resident_invalid","gin_resident_full_groups")]
        ok=ok and bad==0
        if mode==71:
            ok=ok and packed==skipped==full_packed==0
        else:
            ok=ok and (packed+skipped)*8==tile_ages and 0<full_packed<=packed and full_packed<=full_ages*3
        ok=ok and (all(v>0 for v in prof.values()) if r["count"] else all(v==0 for v in prof.values()))
        coverage.append({"case":case,"mode":mode,"pass":r["pass"],"calls":calls,"taps":taps,"simd_note_calls":simd,"unsupported_source":fallback,"cohort_osc_groups":groups,"partial_or_rejected_osc_groups":partial,"cohort_note_fraction":groups*8/calls,"melt_ages":melt,"tail_groups":tail,"tail_note_fraction":tail*16/calls,"tile_calls":tile_calls,"tile_note_ages":tile_ages,"tile_invariant_failures":invariant_failures,"tile_full_24_16_internal_ages":full_ages,"prefix_note_ages":prefix_ages,"sampled_profile":prof,"resident_groups":packed,"shared_or_context_groups":skipped,"invalid_lane_groups":bad,"resident_full_groups":full_packed,"pass_coverage":bool(ok)})
    def read(x):
        return np.fromfile(out/f"pass{x['pass']}-mode{x['mode']}"/f"pad-{case}-host.f32",dtype="<f4").astype(np.float64).reshape(-1,2)
    for m in (119,):
        a0,b0=read(reference),read(same_rate[m])
        assert a0.shape==b0.shape
        def latency(x):
            t=next(t for i,m,c,count,t in raw if i==x["pass"] and c==case)
            return sorted({int(v["latency_samples"]) for v in t})
        la,lb=latency(reference),latency(same_rate[m])
        direct=float(20*np.log10(max(1e-30,np.linalg.norm(b0-a0)/max(1e-30,np.linalg.norm(a0)))))
        stable=len(la)==len(lb)==1 and la==lb
        a,b=a0,b0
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
        screen=stable and relative<=-85 and max_abs<=1e-4 and step<=1e-4 and abs(rms_delta)<=.001 and abs(mono_delta)<=.001 and corr_delta<=1e-4
        quality.append({"case":case,"mode":m,"reference":am,"candidate":bm,"reference_latency_samples":la,"candidate_latency_samples":lb,"stable_declared_latency":stable,"direct_relative_error_db":direct,"compared_samples":len(a),"reference_final_quarter_s_rms":float(np.sqrt(np.mean(a0[-reference["format"][0]//4:]**2))),"candidate_final_quarter_s_rms":float(np.sqrt(np.mean(b0[-reference["format"][0]//4:]**2))),"relative_error_db":relative,"max_abs":max_abs,"max_error_step":step,"rms_delta_db":rms_delta,"mono_rms_delta_db":mono_delta,"corr_delta":corr_delta,"bands":bands,"illustrative_screen":bool(screen)})

summary=[]
for case in range(6):
    for mode in factors:
        traces=[x for i,m,c,count,t in raw if c==case and m==mode and not count for x in t]
        d=float(traces[0]["deadline_ms"])
        for group,t in (("all",traces),("full24-16-nomidi",[x for x in traces if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0])):
            s=sorted(float(x["milliseconds"]) for x in t)
            q=lambda p:s[min(len(s)-1,int(__import__("math").ceil(p*len(s)))-1)]
            summary.append({"case":case,"mode":mode,"group":group,"callbacks":len(s),"mean":statistics.mean(s),"p50":q(.5),"p95":q(.95),"p99":q(.99),"p999":q(.999),"max":s[-1],"deadline":d,"p999_slack":d-q(.999),"worst_slack":d-s[-1],"misses":sum(x>d for x in s)})
for name,items in (("pass-summary.csv",data),("pooled-summary.csv",summary)):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(items[0]));w.writeheader();w.writerows(items)
report={"notice":"Actual full-rate 4x existing bounded source/tail tile (71) vs resident lifetime, coefficient, pitch/drift and bounded cutoff (119). Six same revoiced factory fixtures, 8x2, full24/16 overlap, 6.4s render not necessarily complete tails. Same-mode repeats exact and complete 71 prior raw hash. Direct residual without fitted alignment, latency must match. No rate/tap/tail/FX change. No legacy, full alias, actual Warm-Core bank, installer or DAW qualification.","platform":platform.platform(),"processor":platform.processor(),"coverage":coverage,"parity":parity,"quality":quality,"summary":summary}
(out/"report.json").write_text(json.dumps(report,indent=2))
assert all(x["input_exact"] and x["exact"] and x["repeat_lifecycle_exact"] and x["reference_lifecycle_exact"] and x["prior_4x_prefix_exact"] is not False for x in parity),"new scalar/SIMD or repeat parity/input mismatch"
assert all(x["pass_coverage"] for x in coverage),"unsupported source fallback or SIMD coverage missing"
assert all(sum(x["resident_full_groups"] for x in coverage if x["mode"]==119 and x["pass"]==i)>0 for i in (1,2,5)),"no actual resident control during full overlap"
assert all(x["illustrative_screen"] for x in quality),"bounded numerical screen failed"
print("Actual same-mode parity, lifecycle, coverage and bounded numerical screen passed; deadline misses retained; not release qualification.",flush=True)


