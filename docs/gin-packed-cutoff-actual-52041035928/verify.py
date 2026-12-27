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
root=root/"native-edge-quality/gin-packed-cutoff-actual"
d=json.loads((root/"report.json").read_text())
passes=(71,111,111,71,71,111)
factors={71:4,111:4}
assert len(d["parity"])==36
hashes={};traces={};raw={}
reference_prefixes={0: (141184, '38e2c62ebee366e7acb47819597d2daceb41f166b1c4e183809c05c87e73ceeb'), 1: (153600, '1b86a18dfbe3a62805f3b5bef539376a00b4d2ac909121deddb0d87c986b3bd9'), 2: (307200, 'b17e9e4e519fd25dddbd4a5a3f9d3527e463d0d67b1a32abedb675a1193f8c68'), 3: (153600, '04c7d7135efab6e47360a06ceec50babca95fdf74ff70f330b0da18a379986f8'), 4: (141312, 'b0b7dab28bd919dd5316bbd7984aad36e0b51d14f64e87cd60d69403b19793af'), 5: (307200, '13dc46a87fb0963f1347f004eef86f00f14ff5ecf6590976750724b3c28b32ba')}
prior_full={0: 'fe6093be8dbfef267b12b54dc399c5b28003354139f8cfb04b9e347479f27878', 1: 'adfd5c07dea60982af5045356522e4ddbb3ded041cd8a4fe177be8f77b230529', 2: '1027a4b42537d5ac0713ff8e04fa398c31c6536af22ad67f071bc6a90036056d', 3: '6ec6ca662ae88cb686a1110bcfc9c652c8043915dffed50c58de01a2e5938a9f', 4: 'd423d3232db5716308a9ed370d755b2e970a3a072452c44126eb000dc0adf657', 5: 'ceba636b17dcdb0507fd982d25098d70ba58908ee17fc6f99ec1f1d16e6f4687'}
for pass_i,mode in enumerate(passes):
    p=root/f"pass{pass_i}-mode{mode}"
    rows=list(csv.DictReader((p/"summary.csv").open()))
    assert len(rows)==6
    for r in rows:
        case=int(r["case"]);assert r["mode"]==str(mode) and int(r["render_factor"])==factors[mode]
        assert int(r["peak_active"])==24 and int(r["peak_released"])>=16
        assert all(int(r[k])==0 for k in ("new_calls","new_bytes","delete_calls"))
        y=list(csv.DictReader((p/f"pad-{case}-trace.csv").open()))
        assert len(y)==int(r["callbacks"]) and all(int(x["index"])==i for i,x in enumerate(y))
        assert all(int(x["latency_samples"])>=0 for x in y)
        assert int(r["final_active"])==int(y[-1]["active"]) and int(r["final_released"])==int(y[-1]["released"])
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
        if mode==71:
            n,expected_prefix=reference_prefixes[case];assert hashlib.sha256(f[:n*8]).hexdigest()==expected_prefix and q["prior_4x_prefix_exact"] is True and flt==prior_full[case]
        else:assert q["prior_4x_prefix_exact"] is None
        assert q["input_evidence"]==identity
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
        expected=expected and prefix==0 and (all(v>0 for v in prof.values()) if pass_i>=4 else all(v==0 for v in prof.values()))
        packed,skipped,bad,full_packed=[int(r[k]) for k in ("gin_packed_cutoff_groups","gin_packed_shared_or_context","gin_packed_invalid_lanes","gin_packed_full_groups")]
        assert (packed,skipped,bad,full_packed)==tuple(coverage[k] for k in ("packed_groups","shared_or_context_groups","invalid_lane_groups","packed_full_groups"))
        expected=expected and bad==0
        if mode==71:expected=expected and packed==skipped==full_packed==0
        else:expected=expected and (packed+skipped)*8==ages and full_packed<=packed and full_packed<=fullages*3
        assert coverage["pass_coverage"]==expected
for case in range(6):
    ref=hashes[0,case];bd={m:hashes[passes.index(m),case] for m in factors}
    for i,m in enumerate(passes):
        expected=bd[m]
        q=[x for x in d["parity"] if x["case"]==case and x["pass"]==i][0]
        lifecycle=lambda j:[tuple(int(t[k]) for k in ("midi_events","active","released","latency_samples")) for t in traces[j,case][0]]
        assert q["repeat_lifecycle_exact"]==(lifecycle(i)==lifecycle(passes.index(m)))==True
        assert q["reference_lifecycle_exact"]==(lifecycle(i)==lifecycle(0))==True
        assert q["exact"]==(hashes[i,case]==expected)==True
        assert q["input_exact"]==(hashes[i,case][3]==ref[3])
        assert q["raw_state_exact"]==(q["input_evidence"]["loaded_raw_sha"]==[x for x in d["parity"] if x["case"]==case and x["pass"]==0][0]["input_evidence"]["loaded_raw_sha"])
    for m,idx in [(111,1)]:
        a0,b0=raw[0,case],raw[idx,case]
        la=sorted({int(x["latency_samples"]) for x in traces[0,case][0]})
        lb=sorted({int(x["latency_samples"]) for x in traces[idx,case][0]})
        stable=len(la)==len(lb)==1 and la==lb
        n=len(a0)
        a,b=a0,b0
        e=b-a
        rel=20*np.log10(max(1.e-30,np.linalg.norm(e)/max(1.e-30,np.linalg.norm(a))))
        q=[x for x in d["quality"] if x["case"]==case and x["mode"]==m][0]
        assert la==q["reference_latency_samples"] and lb==q["candidate_latency_samples"] and stable==q["stable_declared_latency"] and n==q["compared_samples"]
        direct=20*np.log10(max(1e-30,np.linalg.norm(b0-a0)/max(1e-30,np.linalg.norm(a0))))
        assert abs(direct-q["direct_relative_error_db"])<1e-9
        rate=ref[0][0]
        assert abs(np.sqrt(np.mean(a0[-rate//4:]**2))-q["reference_final_quarter_s_rms"])<1e-12
        assert abs(np.sqrt(np.mean(b0[-rate//4:]**2))-q["candidate_final_quarter_s_rms"])<1e-12
        w=np.hanning(len(a))[:,None];f=np.fft.rfftfreq(len(a),1/rate)
        x,y=np.fft.rfft(a*w,axis=0),np.fft.rfft(b*w,axis=0)
        db=lambda val:20*np.log10(max(1e-30,val))
        for band in q["bands"]:
            k=(f>=band["lo"])&(f<band["hi"]);r=np.linalg.norm(x[k]);v=np.linalg.norm(y[k])
            assert abs(db(np.linalg.norm((y-x)[k])/max(1e-30,r))-band["relative_error_db"])<1e-7
            assert abs(db(v/max(1e-30,r))-band["level_delta_db"])<1e-7
            assert abs(db(r/max(1e-30,np.linalg.norm(x)))-band["reference_energy_relative_db"])<1e-7
        assert abs(float(rel)-q["relative_error_db"])<1e-9
        assert np.max(np.abs(e))==q["max_abs"] and np.max(np.abs(np.diff(e,axis=0)))==q["max_error_step"]
        rms=lambda x:np.sqrt(np.mean(x*x))
        delta=20*np.log10(rms(b)/max(1e-30,rms(a)))
        mono=20*np.log10(rms(np.mean(b,axis=1))/max(1e-30,rms(np.mean(a,axis=1))))
        corr=abs(np.corrcoef(b.T)[0,1]-np.corrcoef(a.T)[0,1])
        assert abs(delta-q["rms_delta_db"])<1e-12 and abs(mono-q["mono_rms_delta_db"])<1e-12 and abs(corr-q["corr_delta"])<1e-12
        screen=stable and rel<=-85 and q["max_abs"]<=1e-4 and q["max_error_step"]<=1e-4 and abs(delta)<=.001 and abs(mono)<=.001 and corr<=1e-4
        assert q["illustrative_screen"]==screen
assert len(d["summary"])==24 and len(d["quality"])==6
assert all(sum(x["packed_full_groups"] for x in d["coverage"] if x["mode"]==111 and x["pass"]==i)>0 for i in (1,2,5))
for q in d["summary"]:
    rows=[]
    for pass_i,mode in enumerate(passes):
        if mode==q["mode"] and pass_i<4:
            rows+=traces[pass_i,q["case"]][0 if q["group"]=="all" else 1]
    ts=sorted(float(x["milliseconds"]) for x in rows);n=len(ts)
    assert n==q["callbacks"] and sum(x>q["deadline"] for x in ts)==q["misses"]
    assert abs(statistics.mean(ts)-q["mean"])<1e-11
    for key,a in [("p50",.5),("p95",.95),("p99",.99),("p999",.999)]:assert ts[min(n-1,math.ceil(a*n)-1)]==q[key]
    assert ts[-1]==q["max"]
print("36 native WAV/float/input/trace/latency/lifecycle+allocation checks, 24 pooled stats, 6 full-rate metrics and spectral bands verified")
print("parity failed",sum(not x["exact"] or not x["input_exact"] for x in d["parity"]),"coverage failed",sum(not x["pass_coverage"] for x in d["coverage"]),"quality failed",sum(not x["illustrative_screen"] for x in d["quality"]))
for mode in factors:
    print("mode",mode)
    for group in ("all","full24-16-nomidi"):
        rows=[x for x in d["summary"] if x["mode"]==mode and x["group"]==group]
        print(group,"callbacks",sum(x["callbacks"] for x in rows),"misses",sum(x["misses"] for x in rows))
    print("full mean/p999/deadline",[(x["mean"],x["p999"],x["deadline"]) for x in d["summary"] if x["mode"]==mode and x["group"]=="full24-16-nomidi"])
for x in d["quality"]:print("quality",x["case"],x["mode"],x["relative_error_db"],x["max_abs"],x["illustrative_screen"])
for x in d["coverage"]:
    if not x["pass_coverage"]:print("coverage fail",x)


