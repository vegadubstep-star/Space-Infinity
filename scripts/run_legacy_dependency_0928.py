"""Full 4x guarded LOD held fixed; test the separate note dependency candidate."""
import csv, hashlib, json, os, pathlib, platform, subprocess, wave
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/legacy-dependency-paired").resolve()
out.mkdir(parents=True,exist_ok=True)
first={}; passes=[]; pairs={}
suite=("COMPACT","TRIANGLE","TRIANGLE_MOTION","COMPACT_MIXED","NOTE_DEPENDENCY","ATTACK_DEPENDENCY")
base_env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
for x in suite:base_env["INFINITY_"+x+"_SUITE"]="1"
base_env["INFINITY_EDGE_EXPERIMENT"]="1"
base_env["INFINITY_LEGACY_LOD_SUITE"]="1"
base_env.pop("INFINITY_WARP_REFERENCE_ONLY",None)
base_env.pop("INFINITY_EDGE_HQ",None)
base_env.pop("INFINITY_STAGE_PROFILE",None)
base_env.pop("INFINITY_COUNT_GUARDED_LEGACY_LOD",None)
def env_for(factor,audio):
    env=base_env.copy()
    env["INFINITY_GUARDED_LEGACY_LOD"]="1"
    if factor=="dependency":env["INFINITY_LEGACY_DEPENDENCIES"]="1"
    if audio:env.pop("INFINITY_RATE_NO_AUDIO",None)
    else:env["INFINITY_RATE_NO_AUDIO"]="1"
    return env
for i,factor in enumerate(("baseline","dependency","dependency","baseline")):
    folder=out/f"pass{i}-{factor}"
    folder.mkdir(exist_ok=True)
    capture=factor not in first
    if capture:first[factor]=folder
    subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"4"],check=True,env=env_for(factor,capture))
    with (folder/"callbacks.csv").open() as f: rows=list(csv.DictReader(f))
    assert len(rows)==33,(factor,len(rows))
    for r in rows:
        key=tuple(r[k] for k in ("rate","block","voices","notes","scenario","wave","detune"))
        assert all(int(r[k])==0 for k in ("new_calls","new_bytes","delete_calls")),(key,factor,"allocations")
        if int(r["scenario"]) in (23,37,38,39,40,41,42,43,44,45):
            assert int(r["peak_active"])==24 and int(r["peak_released"])==16,(key,factor,"overlap")
        pairs.setdefault(key,{}).setdefault(factor,[]).append(r)
    passes.append({"factor":factor,"pass":i,"cases":rows})
def compare(a,b,count,label):
    ap={x.relative_to(a).as_posix():x for x in a.rglob("*.wav")}
    bp={x.relative_to(b).as_posix():x for x in b.rglob("*.wav")}
    assert set(ap)==set(bp) and len(ap)==count, (label,len(ap),len(bp),set(ap)^set(bp))
    rows=[]
    for name in sorted(ap):
        def pcm(path):
            with wave.open(str(path),"rb") as w:
                return (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()),hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
        hdr,digest=pcm(ap[name]);other,alt=pcm(bp[name])
        rows.append({"name":name,"format":hdr,"candidate_format":other,"base_sha256":digest,"candidate_sha256":alt,"exact":hdr==other and digest==alt})
    return rows
# The previous 144 fixtures and two full-overlap moving warp fixtures remain required; also validate the existing
# stationary warp/nonlinear fixture (84 cases each at 48k and 96k host4x).
parity=compare(first["baseline"],first["dependency"],146,"stress and isolated tones")
warp={}
for name in ("baseline","dependency"):
    folder=out/f"warp-{name}"
    folder.mkdir(exist_ok=True)
    env=env_for(name,True);env["INFINITY_WARP_REFERENCE_ONLY"]="1"
    subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"4"],check=True,env=env)
    warp[name]=folder
warp_parity=compare(warp["baseline"],warp["dependency"],168,"stationary warp and nonlinear")
# Separate untimed-qualification pass: route counters perturb timings, so
# none of its wall times are used in the paired results.
folder=out/"route-coverage";folder.mkdir(exist_ok=True)
env=env_for("dependency",False);env["INFINITY_COUNT_GUARDED_LEGACY_LOD"]="1";env["INFINITY_COUNT_LEGACY_DEPENDENCIES"]="1"
subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"4"],check=True,env=env)
with (folder/"guarded-routes.csv").open() as f: route_counts=list(csv.DictReader(f))
assert len(route_counts)==33
with (folder/"legacy-dependencies-routes.csv").open() as f: dependency_counts=list(csv.DictReader(f))
assert len(dependency_counts)==33
for scenario in (41,42,43,44,45):
    row=next(r for r in dependency_counts if int(r["scenario"])==scenario)
    assert int(row["shared_frames"])>0 and int(row["prepared_note_visits"])>0,(scenario,row)
    if scenario==43:assert int(row["local_cutoff_frames"])>0,(scenario,row)
for scenario,modes in ((44,("mirror","pwm")),(45,("fm","subfm"))):
    row=next(r for r in route_counts if int(r["scenario"])==scenario)
    assert all(int(row[m])>0 for m in modes),(scenario,row)
summary=[]
for key,by in sorted(pairs.items()):
    assert set(by)=={"baseline","dependency"} and all(len(v)==2 for v in by.values())
    counts=[int(row["callbacks"]) for v in by.values() for row in v];assert len(set(counts))==1
    def metrics(rows):
        return {"callbacks":sum(int(r["callbacks"]) for r in rows),"misses":sum(int(r["misses"]) for r in rows),
            "case_mean_ms":sum(float(r["mean_ms"]) for r in rows)/len(rows),
            "worst_repeat_p999_ms":max(float(r["p999_ms"]) for r in rows),
            "max_ms":max(float(r["max_ms"]) for r in rows),"deadline_ms":float(rows[0]["deadline_ms"])}
    summary.append(dict(zip(("rate","block","voices","notes","scenario","wave","detune"),key),baseline=metrics(by["baseline"]),dependency=metrics(by["dependency"])))
report={"system":platform.platform(),"processor":platform.processor(),"passes":passes,"paired":summary,"pcm_parity":parity,"warp_pcm_parity":warp_parity,"guarded_route_counts":route_counts,"dependency_route_counts":dependency_counts,
    "limitations":["4x retained end-to-end; guarded LOD enabled in both. Only proven note-control dependencies and exact local cutoff exponent reuse change. No native-rate sound equivalence claim.","This paired job alone is not release qualification. Full 108 native tests and 119 original presets are also required on the explicitly selected QA default.","No DAW or subjective listening tested."]}
(out/"legacy-dependency-report.json").write_text(json.dumps(report,indent=2))
assert all(r["exact"] for r in parity+warp_parity),"4x PCM parity"

