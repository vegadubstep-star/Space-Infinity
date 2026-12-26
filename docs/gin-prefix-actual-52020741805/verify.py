"""Independent check of actual current native source cohort diagnostics ZIP."""
import csv, hashlib, json, math, pathlib, statistics, sys, wave, zipfile
import numpy as np
from gin_semantic_input_0928 import checked_input
path=pathlib.Path(sys.argv[1]); size=int(sys.argv[2]);sha=sys.argv[3]
assert path.stat().st_size==size
with path.open("rb") as f:assert hashlib.file_digest(f,"sha256").hexdigest()==sha.removeprefix("sha256:")
root=pathlib.Path(sys.argv[4]);root.mkdir(parents=True,exist_ok=True)
with zipfile.ZipFile(path) as z:
    n=len(z.infolist());assert z.testzip() is None
    z.extractall(root)
print("size",size,"sha256",sha,"members",n,"all CRC")
root=root/"native-edge-quality/gin-prefix-actual"
d=json.loads((root/"report.json").read_text())
passes=(63,79,71,87,87,71,79,63,63,79,71,87)
assert len(d["parity"])==72
hashes={};traces={};raw={}
for pass_i,mode in enumerate(passes):
    p=root/f"pass{pass_i}-mode{mode}"
    rows=list(csv.DictReader((p/"summary.csv").open()))
    assert len(rows)==6
    for r in rows:
        case=int(r["case"]);assert r["mode"]==str(mode)
        assert int(r["peak_active"])==24 and int(r["peak_released"])>=16
        assert all(int(r[k])==0 for k in ("new_calls","new_bytes","delete_calls"))
        y=list(csv.DictReader((p/f"pad-{case}-trace.csv").open()))
        assert len(y)==int(r["callbacks"]) and all(int(x["index"])==i for i,x in enumerate(y))
        full=[x for x in y if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0]
        assert len(full)==int(r["full_no_midi"])
        assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in y)==int(r["misses"])
        assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in full)==int(r["full_misses"])
        with wave.open(str(p/f"pad-{case}.wav")) as w:
            fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
            pcm=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
        f=(p/f"pad-{case}-host.f32").read_bytes()
        flt=hashlib.sha256(f).hexdigest()
        assert len(f)==fmt[3]*8 and fmt[1:3]==[2,3] and flt==(p/f"pad-{case}-float-sha.txt").read_text().strip()
        num=np.frombuffer(f,dtype="<f4").reshape(-1,2).astype(np.float64);assert np.isfinite(num).all()
        identity=checked_input(p,case)
        input_id={k:identity[k] for k in ("key","name","factory_sha","scan_routes","semantic_sha")}
        q=[x for x in d["parity"] if x["case"]==case and x["pass"]==pass_i][0]
        assert q["format"]==fmt and q["pcm"]==pcm and q["float"]==flt and q["input"]==input_id
        hashes[pass_i,case]=(fmt,pcm,flt,input_id)
        traces[pass_i,case]=(y,full);raw[pass_i,case]=num
        coverage=[x for x in d["coverage"] if x["case"]==case and x["pass"]==pass_i][0]
        calls,taps,simd,fallback,groups,partial=[int(r[k]) for k in ("gin_calls","gin_tap_samples","gin_simd","gin_fallback","gin_cohort_groups","gin_cohort_reject")]
        expected=calls>0 and taps==8*calls and simd==calls and fallback==0 and groups>0
        melt,tail=[int(r[k]) for k in ("gin_melt_ages","gin_tail_groups")]
        expected=expected and (tail>0 and (case not in (3,5) or melt>0))
        tile,ages,fail,fullages=[int(r[k]) for k in ('gin_tile_calls','gin_tile_note_ages','gin_tile_invariant_failures','gin_tile_full_ages')]
        assert (tile,ages,fail,fullages)==tuple(coverage[k] for k in ('tile_calls','tile_note_ages','tile_invariant_failures','tile_full_24_16_internal_ages'))
        expected=expected and fail==0 and tile>0 and ages>0 and fullages>0
        prefix=int(r['gin_prefix_note_ages'])
        assert prefix==coverage['prefix_note_ages']
        prof={k:int(r[k]) for k in coverage['sampled_profile']}
        assert prof==coverage['sampled_profile']
        expected=expected and (prefix==ages if mode in (79,87) else prefix==0) and (all(v>0 for v in prof.values()) if pass_i>=8 else all(v==0 for v in prof.values()))
        assert coverage["pass_coverage"]==expected
for case in range(6):
    ref=hashes[0,case];bd={71:hashes[2,case],87:hashes[2,case]}
    for i,m in enumerate(passes):
        expected=bd.get(m,ref)
        q=[x for x in d["parity"] if x["case"]==case and x["pass"]==i][0]
        assert q["exact"]==(hashes[i,case]==expected)
        assert q["input_exact"]==(hashes[i,case][3]==ref[3])
        assert q["raw_state_exact"]==(q["input_evidence"]["loaded_raw_sha"]==[x for x in d["parity"] if x["case"]==case and x["pass"]==0][0]["input_evidence"]["loaded_raw_sha"])
    for m,idx in [(71,2),(87,3)]:
        a,b=raw[0,case],raw[idx,case];e=b-a
        rel=20*np.log10(max(1.e-30,np.linalg.norm(e)/max(1.e-30,np.linalg.norm(a))))
        q=[x for x in d["quality"] if x["case"]==case and x["mode"]==m][0]
        assert abs(float(rel)-q["relative_error_db"])<1e-9
        assert np.max(np.abs(e))==q["max_abs"] and np.max(np.abs(np.diff(e,axis=0)))==q["max_error_step"]
        rms=lambda x:np.sqrt(np.mean(x*x))
        delta=20*np.log10(rms(b)/max(1e-30,rms(a)))
        mono=20*np.log10(rms(np.mean(b,axis=1))/max(1e-30,rms(np.mean(a,axis=1))))
        corr=abs(np.corrcoef(b.T)[0,1]-np.corrcoef(a.T)[0,1])
        assert abs(delta-q["rms_delta_db"])<1e-12 and abs(mono-q["mono_rms_delta_db"])<1e-12 and abs(corr-q["corr_delta"])<1e-12
        screen=rel<=-85 and q["max_abs"]<=1e-4 and q["max_error_step"]<=1e-4 and abs(delta)<=.001 and abs(mono)<=.001 and corr<=1e-4
        assert q["illustrative_screen"]==screen
for q in d["summary"]:
    rows=[]
    for pass_i,mode in enumerate(passes[:8]):
        if mode==q["mode"]:
            rows+=traces[pass_i,q["case"]][0 if q["group"]=="all" else 1]
    ts=sorted(float(x["milliseconds"]) for x in rows);n=len(ts)
    assert n==q["callbacks"] and sum(x>q["deadline"] for x in ts)==q["misses"]
    assert abs(statistics.mean(ts)-q["mean"])<1e-11
    for key,a in [("p50",.5),("p95",.95),("p99",.99),("p999",.999)]:assert ts[min(n-1,math.ceil(a*n)-1)]==q[key]
    assert ts[-1]==q["max"]
print("72 native WAV/float/input/trace+allocation checks, 48 pooled stats, 12 bounded numerical metrics verified")
print("parity failed",sum(not x["exact"] or not x["input_exact"] for x in d["parity"]),"coverage failed",sum(not x["pass_coverage"] for x in d["coverage"]),"quality failed",sum(not x["illustrative_screen"] for x in d["quality"]))
for mode in (63,79,71,87):
    print("mode",mode)
    for group in ("all","full24-16-nomidi"):
        rows=[x for x in d["summary"] if x["mode"]==mode and x["group"]==group]
        print(group,"callbacks",sum(x["callbacks"] for x in rows),"misses",sum(x["misses"] for x in rows))
    print("full mean/p999/deadline",[(x["mean"],x["p999"],x["deadline"]) for x in d["summary"] if x["mode"]==mode and x["group"]=="full24-16-nomidi"])
for x in d["quality"]:print("quality",x["case"],x["relative_error_db"],x["max_abs"],x["illustrative_screen"])
for x in d["coverage"]:
    if not x["pass_coverage"]:print("coverage fail",x)

