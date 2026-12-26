"""Actual 4x full processor pad quick elimination, not an installer or beta gate."""
import csv, hashlib, json, os, pathlib, platform, subprocess, wave, statistics
import numpy as np
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/gin-actual").resolve()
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
        f=(p/f"pad-{case}-host.f32").read_bytes()
        assert len(f)==fmt[3]*8 and hashlib.sha256(f).hexdigest()==(p/f"pad-{case}-float-sha.txt").read_text().strip()
        assert fmt[1:3]==[2,3] and np.isfinite(np.frombuffer(f,dtype="<f4")).all()
        hashes.append({"case":case,"pass":i,"mode":mode,"count":count,"format":fmt,"pcm":sha,"float":(p/f"pad-{case}-float-sha.txt").read_text().strip(),"input":(p/f"pad-{case}-input.txt").read_text()})
        raw.append((i,mode,case,count,trace))
# Mirrored three-way comparison, then independent count pass.
for i,mode in enumerate((7,15,23,23,15,7)):one(i,mode)
one(6,23,True)
parity=[];quality=[];coverage=[]
for case in range(6):
    h=[x for x in hashes if x["case"]==case]
    legacy=next(x for x in h if x["mode"]==7)
    new=next(x for x in h if x["mode"]==15)
    for x in h:
        ref=legacy if x["mode"]==7 else new
        parity.append({**x,"exact":all(ref[k]==x[k] for k in ("format","pcm","float","input")),"input_exact":legacy["input"]==x["input"]})
    for r in [r for r in data if int(r["case"])==case]:
        calls,taps,simd,fallback=[int(r[k]) for k in ("gin_calls","gin_tap_samples","gin_simd","gin_fallback")]
        mode=int(r["mode"])
        ok=(calls==taps==simd==fallback==0) if mode==7 else (calls>0 and taps==8*calls and fallback==0 and simd==(calls if mode==23 else 0))
        coverage.append({"case":case,"mode":mode,"pass":r["pass"],"calls":calls,"taps":taps,"simd":simd,"fallback":fallback,"pass_coverage":bool(ok)})
    def read(x):
        return np.fromfile(out/f"pass{x['pass']}-mode{x['mode']}"/f"pad-{case}-host.f32",dtype="<f4").astype(np.float64).reshape(-1,2)
    a,b=read(legacy),read(new)
    def metrics(y):
        return {"peak":float(np.max(np.abs(y))),"rms":float(np.sqrt(np.mean(y*y))),"mono_rms":float(np.sqrt(np.mean(np.mean(y,axis=1)**2))),"corr":float(np.corrcoef(y.T)[0,1]),"max_step":float(np.max(np.abs(np.diff(y,axis=0))))}
    quality.append({"case":case,"legacy":metrics(a),"new":metrics(b),"relative_error_db":float(20*np.log10(max(1e-30,np.linalg.norm(a-b))/max(1e-30,np.linalg.norm(a))))})
summary=[]
for case in range(6):
    for mode in (7,15,23):
        traces=[x for i,m,c,count,t in raw if c==case and m==mode and not count for x in t]
        d=float(traces[0]["deadline_ms"])
        for group,t in (("all",traces),("full24-16-nomidi",[x for x in traces if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0])):
            s=sorted(float(x["milliseconds"]) for x in t)
            q=lambda p:s[min(len(s)-1,int(__import__("math").ceil(p*len(s)))-1)]
            summary.append({"case":case,"mode":mode,"group":group,"callbacks":len(s),"mean":statistics.mean(s),"p50":q(.5),"p95":q(.95),"p99":q(.99),"p999":q(.999),"max":s[-1],"deadline":d,"p999_slack":d-q(.999),"worst_slack":d-s[-1],"misses":sum(x>d for x in s)})
for name,items in (("pass-summary.csv",data),("pooled-summary.csv",summary)):
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(items[0]));w.writeheader();w.writerows(items)
report={"notice":"Actual 4x new Gin-derived saw/square source scalar vs SIMD in revoiced original pads. Different legacy source; no legacy audio parity claim, 3.2 seconds, no release or installer qualification.","platform":platform.platform(),"processor":platform.processor(),"coverage":coverage,"parity":parity,"quality":quality,"summary":summary}
(out/"report.json").write_text(json.dumps(report,indent=2))
assert all(x["input_exact"] and x["exact"] for x in parity),"new scalar/SIMD or repeat parity/input mismatch"
assert all(x["pass_coverage"] for x in coverage),"unsupported source fallback or SIMD coverage missing"
print("Actual source coverage and exact same-source parity passed; deadline misses retained, not qualified release.",flush=True)
