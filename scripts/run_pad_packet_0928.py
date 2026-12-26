"""Same binary exact 4x packet proof + selective source island elimination.
Actual factory processor, no preview/release gate, no installer.
"""
import csv, hashlib, json, math, os, pathlib, platform, statistics, subprocess, wave
import numpy as np
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/pad-packet").resolve();out.mkdir(parents=True,exist_ok=True)
env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
prior_report=json.loads(pathlib.Path("docs/pad-wide-51907257275/report.json").read_text())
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
        assert h["input"]==old["input"] and h["format"]==old["format"]
        if mode!=1023 or not int(r["source_interpolated"]):
            assert all(h[k]==old[k] for k in ("format","pcm","float","input")),("exact prior 4x PCM failed",i,mode,case,h,old)
        rr={**r,"pass":i,"count":count};data.append(rr); hashes.append(h);raw.append((mode,case,count,trace))
        a,b=int(float(r["wave_a"])),int(float(r["wave_b"]));b=a if b==0 else b-1
        owned=all(0<=x<=51 and x!=30 for x in (a,b)) and 0<=int(r["filter_selection"])<7
        packet=owned and int(r["filter_selection"])==0 and int(float(r["warp_a"])) not in (1,4) and int(float(r["warp_b"])) not in (1,4)
        rr["internal_wave_a"]=a;rr["internal_wave_b"]=b;rr["owned_eligible"]=owned;rr["packet_eligible"]=packet
        if owned:
            assert int(r["owned_tiles"])>0 and int(r["owned_full_frames"])>0
            assert int(r["worker_done"])>0 and int(r["worker_threads"])>0
            assert int(r["accepted"])==int(r["caller_claimed"])+int(r["worker_done"])
            assert int(r["duplicates"])==int(r["worker_cancelled"])
            assert int(r["wide_tiles"])>0 and int(r["wide_full_frames"])>0
        else:
            assert int(r["owned_tiles"])==0 and int(r["unsupported_tiles"])>0
        if mode!=255 and packet:
            assert int(r["packet_jobs"])>0 and int(r["packet_samples"])>0,(case,r)
        else: assert all(int(r[k])==0 for k in ("packet_jobs","packet_samples","source_jobs","source_evaluated","source_interpolated"))
        assert int(r["source_full_samples"])==int(r["source_evaluated"])+int(r["source_interpolated"])
        assert int(r["source_full_samples"])<=2*int(r["packet_samples"])
        assert int(r["packet_samples"])<=int(r["owned_note_samples"])
        if mode!=1023:assert int(r["source_interpolated"])==0
        if count and int(r["source_interpolated"]):
            assert float(r["source_ref_power"])>0 and float(r["source_error_power"])>=0
        elif not count or mode!=1023:
            assert all(float(r[k])==0 for k in ("source_ref_power","source_error_power","source_max_error"))
# Exact prerequisite first. If it fails, don't spend another pass on a
# nonqualified architecture. Then paired same-binary approximate candidate.
one(0,511)
for i,mode in enumerate((255,1023,1023,255),1):one(i,mode)
one(5,1023,True)
one(6,511,True)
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
# Quantify actual uncompressed host PCM difference. Metrics not psychoacoustic
# or DAW listening, and not complete alias decomposition.
def dbp(p):return 10*math.log10(max(1.e-300,p))
def rel(a,b):return dbp(float(np.sum(np.square(a)))/max(1.e-300,float(np.sum(np.square(b)))))
def rms(a):return dbp(float(np.mean(np.square(a))))
def corr(a):
    return float(np.dot(a[:,0],a[:,1])/max(1.e-300,np.linalg.norm(a[:,0])*np.linalg.norm(a[:,1])))
def spectrum(x,rate):
    return np.fft.rfft(x*np.hanning(len(x))[:,None],axis=0),np.fft.rfftfreq(len(x),1./rate)
quality=[]
for case in range(6):
    x=np.fromfile(out/"pass1-mode255"/f"pad-{case}-host.f32",dtype="<f4").astype(np.float64).reshape(-1,2)
    y=np.fromfile(out/"pass2-mode1023"/f"pad-{case}-host.f32",dtype="<f4").astype(np.float64).reshape(-1,2)
    assert x.shape==y.shape and np.isfinite(x).all() and np.isfinite(y).all()
    r=next(z for z in data if int(z["case"])==case and z["mode"]=="1023" and z["count"])
    rate=int(r["rate"]);e=y-x;xf,f=spectrum(x,rate);yf,_=spectrum(y,rate);ef=yf-xf
    def bpow(z,lo,hi):return float(np.sum(np.square(np.abs(z[(f>=lo)&(f<hi)]))))
    a={"case":case,"name":r["name"],"rate":rate,"block":int(r["block"]),"wet":int(r["wet"]),
       "frames":len(x),"source_interpolated":int(r["source_interpolated"]),"source_full_samples":int(r["source_full_samples"]),
       "source_skip_rel_db":dbp(float(r["source_error_power"])/max(1.e-300,float(r["source_ref_power"]))) if int(r["source_interpolated"]) else None,
       "source_skip_max_abs":float(r["source_max_error"]),"host_relative_db":rel(e,x),"host_max_abs":float(np.max(np.abs(e))),
       "rms_delta_db":rms(y)-rms(x),"mono_rms_delta_db":rms(y.mean(axis=1))-rms(x.mean(axis=1)),
       "correlation_delta":corr(y)-corr(x),"peak_delta":float(np.max(np.abs(y))-np.max(np.abs(x))),
       "max_step_delta":float(np.max(np.abs(np.diff(y,axis=0)))-np.max(np.abs(np.diff(x,axis=0))))}
    for lo,hi in ((0,200),(200,2000),(2000,8000),(8000,16000),(16000,20000)):
        bp=bpow(xf,lo,hi);a[f"band_{lo}_{hi}_delta_db"]=dbp(bpow(yf,lo,hi)/max(1.e-300,bp))
        a[f"band_{lo}_{hi}_relative_error_db"]=dbp(bpow(ef,lo,hi)/max(1.e-300,bp))
    # Explicit illustrative conservative research screen, not perceptual pass.
    a["research_screen"]=not a["source_interpolated"] or (
        a["source_skip_rel_db"]<=-80 and a["source_skip_max_abs"]<1.e-4 and
        a["host_relative_db"]<=-90 and a["host_max_abs"]<1.e-4 and
        abs(a["rms_delta_db"])<.01 and abs(a["mono_rms_delta_db"])<.01 and abs(a["correlation_delta"])<.001 and a["max_step_delta"]<1.e-5)
    quality.append(a)
# Actual original full-rate route counts must be identical; source route
# count includes skipped evaluations but separate evaluated/interpolated count.
source_keys=("physical_cached","physical_dynamic","physical_warp","custom_cached","custom_dynamic","custom_warp","legacy_raw","legacy_custom","legacy_band")
coverage={}
for mode in (511,1023):
    rs=[x for x in data if x["count"] and int(x["mode"])==mode]
    c={k:sum(int(x[k]) for x in rs) for k in (*source_keys,"tile_frames","tile_note_samples","tile_full_frames","tile_fallback_frames","packet_jobs","packet_samples","packet_restarts","source_jobs","source_evaluated","source_interpolated","source_full_samples","source_rejected")}
    assert all(c[k]==prior_report["coverage"][k] for k in source_keys),("original source multiplicity mismatch",mode,c)
    assert c["packet_jobs"]>0 and c["source_jobs"]>0 and c["source_full_samples"]==c["source_evaluated"]+c["source_interpolated"]
    if mode==1023:assert c["source_interpolated"]>0,"actual selective source not exercised"
    coverage[str(mode)]=c
# Mode 511 is single timing attribution; 255/1023 are paired ABBA.
summary=[]
for case in range(6):
    for mode in (255,511,1023):
        traces=[x for m,c,count,t in raw if c==case and m==mode and not count for x in t]
        d=float(traces[0]["deadline_ms"])
        for group,t in (("all",traces),("full24-16-nomidi",[x for x in traces if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0])):
            s=sorted(float(x["milliseconds"]) for x in t);q=lambda p:s[min(len(s)-1,math.ceil(p*len(s))-1)]
            summary.append({"case":case,"mode":mode,"group":group,"callbacks":len(s),"mean":statistics.mean(s),"p50":q(.5),"p95":q(.95),"p99":q(.99),"p999":q(.999),"max":s[-1],"deadline":d,"p999_slack":d-q(.999),"worst_slack":d-s[-1],"misses":sum(x>d for x in s)})
for name,items in (("pass-summary.csv",data),("pooled-summary.csv",summary),("quality.csv",quality)):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(items[0]));w.writeheader();w.writerows(items)
report={"notice":"Research only: exact 4x packet prerequisite and selective 2x physical source contribution comparison with original full4x downstream. Actual 3.2s six pad stress overrides, not full tail/2/4note/119 audits, installer or DAW; no release qualification. Source raw skip audit is weighted mid/side isolated sum and not complete alias or perceptual evidence.",
        "platform":platform.platform(),"processor":platform.processor(),"coverage":coverage,"parity":parity,"summary":summary,"quality":quality}
(out/"report.json").write_text(json.dumps(report,indent=2))
print("Actual packet/source metrics:",json.dumps({"coverage":coverage,"quality":quality,"summary":summary}),flush=True)
# A measured failed quality or CPU screen is a valid negative research result,
# not a pass of any release gate or an excuse to ship. Correctness assertions
# above are mandatory independent of the measured speed/sound result.
