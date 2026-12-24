"""Same-binary native oscillator quality comparison. Diagnostic only."""
import csv, json, math, os, pathlib, platform, subprocess, sys, wave
import numpy as np

root = pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
names = {"Space Infinity Smoke", "SpaceInfinitySmoke", "Space Infinity Smoke.exe", "SpaceInfinitySmoke.exe"}
executables = [p.resolve() for p in root.rglob("*") if p.is_file() and p.name in names]
assert len(executables) == 1, executables
out = pathlib.Path("release/native-edge-quality").resolve()
out.mkdir(parents=True, exist_ok=True)
order = ["4x", "1x", "1x-hq-prev", "1x-hq", "1x-hq-mip-prev", "1x-hq-mip-four", "1x-hq-mip", "1x-hq-triangle", "1x-hq-triangle-vector", "1x-hq-compact-mixed", "1x-hq-note-shared", "1x-hq-attack-shared", "1x-hq-attack-shared", "1x-hq-note-shared", "1x-hq-compact-mixed", "1x-hq-triangle-vector", "1x-hq-triangle", "1x-hq-mip", "1x-hq-mip-four", "1x-hq-mip-prev", "1x-hq", "1x-hq-prev", "1x", "4x"]  # mirrored ABBA
factors = ("4x", "1x", "1x-hq-prev", "1x-hq", "1x-hq-mip-prev", "1x-hq-mip-four", "1x-hq-mip","1x-hq-triangle","1x-hq-triangle-vector","1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared")
cases = {}
first = {}
for index, factor in enumerate(order):
    folder = out / f"pass{index}-{factor}"
    folder.mkdir(exist_ok=True)
    env = os.environ.copy()
    env["INFINITY_EDGE_EXPERIMENT"] = "1"
    env["INFINITY_COMPACT_SUITE"] = "1"
    env["INFINITY_TRIANGLE_SUITE"] = "1"
    env["INFINITY_TRIANGLE_MOTION_SUITE"] = "1"
    env["INFINITY_COMPACT_MIXED_SUITE"] = "1"
    env["INFINITY_NOTE_DEPENDENCY_SUITE"] = "1"
    env["INFINITY_ATTACK_DEPENDENCY_SUITE"] = "1"
    if factor == "1x-hq-attack-shared": env.pop("INFINITY_ATTACK_DEPENDENCY_PREVIOUS",None)
    else: env["INFINITY_ATTACK_DEPENDENCY_PREVIOUS"] = "1"
    if factor in ("1x-hq-note-shared","1x-hq-attack-shared"): env.pop("INFINITY_NOTE_DEPENDENCIES_PREVIOUS",None)
    else: env["INFINITY_NOTE_DEPENDENCIES_PREVIOUS"] = "1"
    if factor in ("1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared"): env.pop("INFINITY_COMPACT_MIXED_PREVIOUS",None)
    else: env["INFINITY_COMPACT_MIXED_PREVIOUS"] = "1"
    if factor in ("1x-hq-triangle-vector","1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared"): env.pop("INFINITY_TRIANGLE_VECTOR_PREVIOUS",None)
    else: env["INFINITY_TRIANGLE_VECTOR_PREVIOUS"] = "1"
    if factor in ("1x-hq-triangle","1x-hq-triangle-vector","1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared"): env.pop("INFINITY_RAW_TRIANGLE_PREVIOUS",None)
    else: env["INFINITY_RAW_TRIANGLE_PREVIOUS"] = "1"
    if factor in ("1x-hq-prev","1x-hq","1x-hq-mip-prev","1x-hq-mip-four","1x-hq-mip","1x-hq-triangle","1x-hq-triangle-vector","1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared"): env["INFINITY_EDGE_HQ"] = "1"
    else: env.pop("INFINITY_EDGE_HQ",None)
    # Compare against the already verified prepared AVX2 candidate,
    # not the older division-heavy stack. Prepared stays enabled in both.
    env.pop("INFINITY_EDGE_PREVIOUS",None)
    if factor in ("1x-hq-mip-prev","1x-hq-mip-four","1x-hq-mip","1x-hq-triangle","1x-hq-triangle-vector","1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared"): env["INFINITY_COMPACT_MIP"]="1"
    else: env.pop("INFINITY_COMPACT_MIP",None)
    if factor=="1x-hq-mip-prev": env["INFINITY_COMPACT_VECTOR_PREVIOUS"]="1"
    else: env.pop("INFINITY_COMPACT_VECTOR_PREVIOUS",None)
    if factor=="1x-hq-mip-four": env["INFINITY_COMPACT_WIDE_PREVIOUS"]="1"
    else: env.pop("INFINITY_COMPACT_WIDE_PREVIOUS",None)
    if factor=="1x-hq-prev": env["INFINITY_EDGE_LOOKUP_PREVIOUS"]="1"
    else: env.pop("INFINITY_EDGE_LOOKUP_PREVIOUS",None)
    if factor in first:
        env["INFINITY_RATE_NO_AUDIO"] = "1"
    else:
        env.pop("INFINITY_RATE_NO_AUDIO", None)
        first[factor] = folder
    subprocess.run([str(executables[0]), "--rate-architecture-0928", str(folder), "4" if factor=="4x" else "1"], check=True, env=env)
    with (folder / "callbacks.csv").open(newline="") as f:
        rows = list(csv.DictReader(f))
    assert len(rows) == 31, (factor, len(rows))
    for row in rows:
        key = tuple(row[k] for k in ("rate", "block", "voices", "notes", "scenario", "wave", "detune"))
        cases.setdefault(key, {}).setdefault(factor, []).append(row)

def db(x):
    return 10 * math.log10(max(float(x), 1e-30))

summary = []
for key, by_factor in sorted(cases.items()):
    assert set(by_factor) == set(factors) and all(len(v) == 2 for v in by_factor.values()), key
    values = {}
    for factor, rows in by_factor.items():
        values[factor] = {
            "mean_ms": float(np.mean([float(r["mean_ms"]) for r in rows])),
            "worst_repeat_p99_ms": max(float(r["p99_ms"]) for r in rows),
            "worst_repeat_p999_ms": max(float(r["p999_ms"]) for r in rows),
            "maximum_ms": max(float(r["max_ms"]) for r in rows),
            "misses": sum(int(r["misses"]) for r in rows),
            "callbacks": sum(int(r["callbacks"]) for r in rows),
            "peak_active": [int(r["peak_active"]) for r in rows],
            "peak_released": [int(r["peak_released"]) for r in rows],
            "deadline_ms": float(rows[0]["deadline_ms"]),
            "tracked_allocations": sum(int(r["new_calls"]) + int(r["delete_calls"]) for r in rows),
        }
        values[factor]["deadline_pass"] = values[factor]["misses"] == 0
        values[factor]["headroom_pass"] = values[factor]["worst_repeat_p999_ms"] <= 0.5 * values[factor]["deadline_ms"]
    for factor, value in values.items():
        assert value["callbacks"]==values["4x"]["callbacks"], (key,factor)
        assert value["tracked_allocations"]==0, (key,factor,"tracked allocations")
    if key[4] in ("23","37","38","39","40","41","42","43"):
        for factor,value in values.items():
            assert value["peak_active"]==[24,24] and value["peak_released"]==[16,16], (key,factor,"polyphony")
    summary.append(dict(zip(("rate","block","voices","notes","scenario","wave","detune"), key), factors=values))

def pcm(path):
    with wave.open(str(path), "rb") as f:
        assert f.getsampwidth() == 3, path
        channels = f.getnchannels()
        rate = f.getframerate()
        raw = np.frombuffer(f.readframes(f.getnframes()), dtype=np.uint8).reshape(-1,3).astype(np.int32)
    data = raw[:,0] | (raw[:,1] << 8) | (raw[:,2] << 16)
    data = ((data ^ 0x800000) - 0x800000).astype(np.float64).reshape(-1, channels) / 8388608
    return rate, data

def audio_metrics(path):
    rate, x = pcm(path)
    if path.parent.name == "tone":
        x = x[-rate:]
    assert x.shape[1] == 2 and len(x) > 0
    l, r = x.T
    mid, side = (l+r)/2, (l-r)/2
    power = np.mean(x*x)
    assert power > 1e-16, path
    length = min(len(x), rate)
    window = np.hanning(length)
    z = np.fft.rfft(x[:length] * window[:,None], axis=0)
    bins = np.fft.rfftfreq(length, 1/rate)
    spec = np.sum(abs(z)**2, axis=1)
    total = max(float(spec.sum()), 1e-30)
    bands = {}
    for lo, hi in [(20,120),(120,500),(500,2000),(2000,8000),(8000,16000),(16000,24000)]:
        bands[f"{lo}-{hi}"] = db(spec[(bins>=lo)&(bins<hi)].sum()/total)
    result = {"rms_dbfs": db(power), "peak_dbfs": db(np.max(x*x)),
            "mono_energy_relative_db": db(np.mean(mid*mid)/power),
            "side_energy_relative_db": db(np.mean(side*side)/power),
            "stereo_corr": float(np.dot(l,r)/max(np.linalg.norm(l)*np.linalg.norm(r),1e-30)),
            "centroid_hz": float(np.dot(bins,spec)/total), "relative_band_db": bands,
            "max_sample_step": float(np.max(abs(np.diff(x,axis=0))))}
    # Coherent one-second deterministic dry fixtures: evaluate the energy
    # below the fundamental and outside its harmonic neighborhoods. In the
    # character mode, modulation/drift can also contribute, so this is a
    # nonharmonic-energy proxy, not a universal alias measurement.
    if path.parent.name == "tone":
        _, expected_rate, note, shape, mode = path.stem.split("-")
        assert rate == int(expected_rate)
        freq = 440*2**((int(note)-69)/12)
        harmonic_distance = np.abs(bins - np.round(bins/freq)*freq)
        residual = (bins>20)&(harmonic_distance>3)
        result["nonharmonic_relative_db"] = db(spec[residual].sum()/total)
        result["subfundamental_relative_db"] = db(spec[(bins>=20)&(bins<.8*freq)].sum()/total)
    return result

audio = []
files = sorted(p.relative_to(first["4x"]) for p in first["4x"].rglob("*.wav"))
assert len(files)==144, (len(files),"missing reference WAVs")
for factor in ("1x","1x-hq-prev","1x-hq","1x-hq-mip-prev","1x-hq-mip-four","1x-hq-mip","1x-hq-triangle","1x-hq-triangle-vector","1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared"):
    assert sorted(p.relative_to(first[factor]) for p in first[factor].rglob("*.wav")) == files
for file in files:
    ref = audio_metrics(first["4x"]/file)
    alternatives = {}
    for factor in ("1x","1x-hq-prev","1x-hq","1x-hq-mip-prev","1x-hq-mip-four","1x-hq-mip","1x-hq-triangle","1x-hq-triangle-vector","1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared"):
        cur = audio_metrics(first[factor]/file)
        deltas = {k:cur[k]-ref[k] for k in ("rms_dbfs","peak_dbfs","mono_energy_relative_db","stereo_corr","centroid_hz","max_sample_step")}
        deltas["relative_band_db"] = {k:cur["relative_band_db"][k]-v for k,v in ref["relative_band_db"].items()}
        # Flag changes, not perceptual acceptance. High-rate reference is
        # not ground truth for every waveform; listening is still necessary.
        flags = []
        if abs(deltas["rms_dbfs"])>1: flags.append("level")
        if abs(deltas["mono_energy_relative_db"])>1: flags.append("mono")
        if abs(deltas["stereo_corr"])>.08: flags.append("stereo")
        if abs(deltas["relative_band_db"]["120-500"])>1: flags.append("body")
        if abs(deltas["relative_band_db"]["2000-8000"])>1: flags.append("presence")
        alternatives[factor] = {"metrics":cur,"delta_from_4x":deltas,"review_flags":flags}
    audio.append({"file":str(file),"reference_4x":ref,"alternatives":alternatives})

# Actual aligned processor render parity: a specialization must not silently
# change oscillator character, phase, width or tails versus previous HQ.
# Preserve every fixture, not just spectral summaries or a quiet section.
hq_parity=[]
for file in files:
    rate, old=pcm(first["1x-hq-prev"]/file)
    rate2, cur=pcm(first["1x-hq"]/file)
    assert rate==rate2 and old.shape==cur.shape, file
    diff=cur-old
    rms=db(np.mean(diff*diff)/max(np.mean(old*old),1e-30))
    peak=float(np.max(abs(diff)))
    hq_parity.append({"file":str(file),"relative_null_db":rms,"peak_abs":peak})
    hq_parity[-1]["pass"]=rms<=-90 and peak<=2.e-5
(out/"prepared-hq-parity.json").write_text(json.dumps(hq_parity,indent=2),encoding="utf-8")
print(f"Previous/new HQ aligned parity: {len(hq_parity)} fixtures, worst null {max(x['relative_null_db'] for x in hq_parity):.2f} dB, max difference {max(x['peak_abs'] for x in hq_parity):.8g}")

# Compare original scalar compact with optimized compact, including scan
# and note-local modulation. No harmonic or quality tradeoff permitted.
compact_vector_parity=[]
for file in files:
    rate, old=pcm(first["1x-hq-mip-prev"]/file)
    rate2, cur=pcm(first["1x-hq-mip"]/file)
    assert rate==rate2 and old.shape==cur.shape, file
    diff=cur-old
    null=db(np.mean(diff*diff)/max(np.mean(old*old),1e-30));peak=float(np.max(abs(diff)))
    compact_vector_parity.append(dict(file=str(file),relative_null_db=null,peak_abs=peak,passed=null<=-90 and peak<=2.e-5))
(out/"compact-vector-parity.json").write_text(json.dumps(compact_vector_parity,indent=2),encoding="utf-8")
compact_wide_parity=[]
for file in files:
    rate, old=pcm(first["1x-hq-mip-four"]/file)
    rate2, cur=pcm(first["1x-hq-mip"]/file)
    assert rate==rate2 and old.shape==cur.shape, file
    diff=cur-old
    null=db(np.mean(diff*diff)/max(np.mean(old*old),1e-30));peak=float(np.max(abs(diff)))
    compact_wide_parity.append(dict(file=str(file),relative_null_db=null,peak_abs=peak,passed=null<=-90 and peak<=2.e-5))
(out/"compact-wide-parity.json").write_text(json.dumps(compact_wide_parity,indent=2),encoding="utf-8")

# Exact same oscillator and pitch at a separate actual high-rate reference.
# Compare relative harmonic amplitudes, not broad-band brightness or subjective
# quality. High-rate 4x is not an ideal reference for arbitrary nonlinear paths.
def harmonic_relative(path, note, harmonics):
    rate, signal = pcm(path)
    x=signal[-rate:].mean(axis=1)
    z=np.abs(np.fft.rfft(x*np.hanning(len(x))))
    freq=440*2**((note-69)/12)
    def peak(h):
        idx=round(freq*h)
        assert idx+2 < len(z), (rate, note, h)
        return max(float(np.max(z[max(0,idx-2):idx+3])),1e-30)
    fundamental=peak(1)
    # For MIDI 69 and 81 these are exact integer-frequency harmonic bins.
    return {h:20*math.log10(peak(h)/fundamental) for h in harmonics}
mip_harmonics=[]
for rate in (44100,48000,96000):
    for note in (69,81):
        for shape in (3,37,40):
            path=pathlib.Path(f"tone/tone-{rate}-{note}-{shape}-0.wav")
            refpath=pathlib.Path(f"tone/tone-96000-{note}-{shape}-0.wav")
            hs=[h for h in range(1,17) if h*440*2**((note-69)/12)<.35*rate]
            reference=harmonic_relative(first["4x"]/refpath,note,hs)
            old=harmonic_relative(first["1x-hq"]/path,note,hs)
            new=harmonic_relative(first["1x-hq-mip"]/path,note,hs)
            for h in hs:
                mip_harmonics.append(dict(rate=rate,note=note,shape=shape,harmonic=h,
                    reference_dbc=reference[h],previous_dbc=old[h],compact_dbc=new[h],
                    previous_error_db=old[h]-reference[h],compact_error_db=new[h]-reference[h]))
with (out/"compact-actual-harmonics.csv").open("w",newline="") as f:
    w=csv.DictWriter(f,fieldnames=list(mip_harmonics[0]));w.writeheader();w.writerows(mip_harmonics)
# The specific observed attenuation of audible triangle harmonics is the
# hypothesis for this candidate. Keep every existing gate; add this gate.
triangle_gate=[r for r in mip_harmonics if r["rate"]==48000 and r["note"]==81 and r["shape"]==3 and r["harmonic"] in (9,11)]
assert len(triangle_gate)==2
for r in triangle_gate:
    r["pass"]=abs(r["compact_error_db"])<=1.0 and abs(r["previous_error_db"])-abs(r["compact_error_db"])>=1.0
(out/"compact-triangle-gate.json").write_text(json.dumps(triangle_gate,indent=2),encoding="utf-8")
print("Actual compact triangle 9th/11th:",triangle_gate)
# Unaffected isolated sources, legacy raw triangle, samples, and pure-saw
# processor workloads must remain aligned; only intended clean families change.
mip_unchanged=[]
for file in files:
    if file.parent.name=="tone":
        _, rate, note, shape, mode = file.stem.split("-")
        if shape in ("3","37","40") and mode!="1": continue
    elif not (file.name.startswith("render--1-") or file.name.startswith("render-0-") or file.name.startswith("render-1-")):
        continue
    rate,old=pcm(first["1x-hq"]/file);rate2,new=pcm(first["1x-hq-mip"]/file)
    assert rate==rate2 and old.shape==new.shape
    diff=new-old
    null=db(np.mean(diff*diff)/max(np.mean(old*old),1e-30));peak=float(np.max(abs(diff)))
    mip_unchanged.append(dict(file=str(file),relative_null_db=null,peak_abs=peak,passed=null<=-90 and peak<=2.e-5))
(out/"compact-unchanged-parity.json").write_text(json.dumps(mip_unchanged,indent=2),encoding="utf-8")

# Actual same-pitch oscillator fold gate (not a listening claim).
# At 48k the raw triangle's odd 55th harmonic folds to 400 Hz for A5.
# Compare against its previous HQ and a separately rendered actual 96k/4x
# reference. Check all odd low harmonics; preserve every unrelated fixture.
slope_parity=[]
for file in files:
    changed=(file.parent.name=="tone" and file.stem.split("-")[-2:]==["3","1"]) or file.name in ("render-3-8-39.wav","render-3-8-40.wav")
    if changed: continue
    r,a=pcm(first["1x-hq-mip"]/file); r2,b=pcm(first["1x-hq-triangle"]/file)
    assert r==r2 and a.shape==b.shape
    diff=b-a
    null=db(np.mean(diff*diff)/max(np.mean(a*a),1e-30));peak=float(np.max(abs(diff)))
    slope_parity.append(dict(file=str(file),relative_null_db=null,peak_abs=peak,passed=null<=-90 and peak<=2.e-5))
(out/"raw-triangle-unaffected-parity.json").write_text(json.dumps(slope_parity,indent=2),encoding="utf-8")
def folded_bin(path, hz, fundamental):
    rate,signal=pcm(path)
    z=np.abs(np.fft.rfft(signal[-rate:].mean(axis=1)*np.hanning(rate)))
    return 20*math.log10(max(float(np.max(z[hz-2:hz+3])),1e-30)/max(float(np.max(z[fundamental-2:fundamental+3])),1e-30))
path=pathlib.Path("tone/tone-48000-81-3-1.wav")
refpath=pathlib.Path("tone/tone-96000-81-3-1.wav")
fold_old=folded_bin(first["1x-hq-mip"]/path,400,880)
fold_new=folded_bin(first["1x-hq-triangle"]/path,400,880)
fold_ref=folded_bin(first["4x"]/path,400,880)
hs=[1,3,5,7,9,11]
old_h=harmonic_relative(first["1x-hq-mip"]/path,81,hs)
new_h=harmonic_relative(first["1x-hq-triangle"]/path,81,hs)
ref_h=harmonic_relative(first["4x"]/refpath,81,hs)
slope_gate=dict(fold_bin_hz=400,old_dbc=fold_old,new_dbc=fold_new,reference_4x_dbc=fold_ref,
                old_harmonics=old_h,new_harmonics=new_h,reference_harmonics=ref_h,
                passed=fold_old-fold_new>=30 and fold_new<=-95 and max(abs(new_h[h]-ref_h[h]) for h in hs)<=1)
(out/"raw-triangle-fold-gate.json").write_text(json.dumps(slope_gate,indent=2),encoding="utf-8")
print("Raw triangle measured fold and harmonics",slope_gate)
vector_fold_dbc=folded_bin(first["1x-hq-triangle-vector"]/path,400,880)
vector_h=harmonic_relative(first["1x-hq-triangle-vector"]/path,81,hs)
vector_fold_gate=dict(fold_bin_hz=400,old_dbc=fold_old,new_dbc=vector_fold_dbc,reference_4x_dbc=fold_ref,
                 new_harmonics=vector_h,reference_harmonics=ref_h,
                 passed=fold_old-vector_fold_dbc>=30 and vector_fold_dbc<=-95 and max(abs(vector_h[h]-ref_h[h]) for h in hs)<=1)
(out/"raw-triangle-vector-fold-gate.json").write_text(json.dumps(vector_fold_gate,indent=2),encoding="utf-8")

# All actual captures, including high triangle overlap and detune movement,
# must match the same corrected waveform before vectorization.
triangle_vector_parity=[]
for file in files:
    r,a=pcm(first["1x-hq-triangle"]/file);r2,b=pcm(first["1x-hq-triangle-vector"]/file)
    assert r==r2 and a.shape==b.shape
    diff=b-a
    null=db(np.mean(diff*diff)/max(np.mean(a*a),1e-30));peak=float(np.max(abs(diff)))
    triangle_vector_parity.append(dict(file=str(file),relative_null_db=null,peak_abs=peak,passed=null<=-90 and peak<=2.e-5))
(out/"raw-triangle-vector-parity.json").write_text(json.dumps(triangle_vector_parity,indent=2),encoding="utf-8")


# Outlier attribution: on Mac compare wall time with the current audio
# thread's CPU time. Do not excuse wall-time deadline misses as harmless.
outliers = []
thread_summary = []
def percentiles(x):
    if not x: return None
    return dict(zip(("p50","p95","p99","p999","max"),[float(v) for v in np.percentile(x,[50,95,99,99.9,100])]))
for index, factor in enumerate(order):
    folder = out / f"pass{index}-{factor}"
    for path in sorted(folder.glob("callback-trace-*.csv")):
        cpu_times, thread_cycles, wall_times = [], [], []
        cpu_misses, wall_only_misses = 0, 0
        with path.open(newline="") as stream:
            for row in csv.DictReader(stream):
                wall = float(row["milliseconds"])
                deadline = float(row["deadline_ms"])
                cpu = float(row["thread_cpu_ms"])
                cycles = int(row.get("thread_cycles", -1))
                wall_times.append(wall)
                if cpu>=0:
                    cpu_times.append(cpu)
                    cpu_misses+=int(cpu>deadline)
                    wall_only_misses+=int(wall>deadline and cpu<deadline)
                if cycles>=0: thread_cycles.append(cycles)
                if wall > deadline:
                    outliers.append({"factor":factor,"repeat":index,"case":path.name,"index":int(row["index"]),
                                     "wall_ms":wall,"thread_cpu_ms":cpu,"thread_cycles":cycles,"deadline_ms":deadline,
                                     "midi_events":int(row["midi_events"]),"active":int(row["active"]),
                                     "released":int(row["released"]),
                                     "cpu_below_deadline":None if cpu<0 else cpu<deadline})
        thread_summary.append({"factor":factor,"repeat":index,"case":path.name,"callbacks":len(wall_times),
                               "wall_ms":percentiles(wall_times),"thread_cpu_ms":percentiles(cpu_times),
                               "thread_cycles":percentiles(thread_cycles),
                               "cpu_misses":cpu_misses if cpu_times else None,
                               "wall_only_misses":wall_only_misses if cpu_times else None})
report = {"diagnostic_only":True,"outliers":outliers,"thread_summary":thread_summary,"machine":platform.platform(),"processor":platform.processor(),
          "order":order,"cases":summary,"audio":audio,
          "limitations":["Hosted CPU timing is not a studio baseline.",
                         "Relative spectral band metrics are not aliasing measurements or human listening.",
                         "1x-hq changes plain saw/pulse and onset, 1x-hq-mip additionally changes unwarped clean triangle/authored families. Neither validates the final selective nonlinear DSP architecture. Windows thread cycles are raw diagnostic data, not time or an excuse for deadline misses.",
                         "No rate mode is approved for release by this script."]}
(out/"rate-report.json").write_text(json.dumps(report,indent=2), encoding="utf-8")
for factor in factors:
    print(f"{factor}: deadline-passing cases {sum(row['factors'][factor]['deadline_pass'] for row in summary)}/{len(summary)}; "
          f"headroom cases {sum(row['factors'][factor]['headroom_pass'] for row in summary)}/{len(summary)}; "
          f"misses {sum(row['factors'][factor]['misses'] for row in summary)}")
print("Audio review flags: ", {factor: sum(bool(row["alternatives"][factor]["review_flags"]) for row in audio) for factor in ("1x","1x-hq-prev","1x-hq","1x-hq-mip-prev","1x-hq-mip-four","1x-hq-mip","1x-hq-triangle","1x-hq-triangle-vector","1x-hq-compact-mixed","1x-hq-note-shared","1x-hq-attack-shared")})

assert all(x["pass"] for x in hq_parity), [x for x in hq_parity if not x["pass"]]
assert all(x["pass"] for x in triangle_gate), triangle_gate
assert all(x["passed"] for x in mip_unchanged), [x for x in mip_unchanged if not x["passed"]]

assert all(x["passed"] for x in compact_vector_parity), [x for x in compact_vector_parity if not x["passed"]]

assert all(x["passed"] for x in compact_wide_parity), [x for x in compact_wide_parity if not x["passed"]]

assert all(x["passed"] for x in slope_parity), [x for x in slope_parity if not x["passed"]]
assert slope_gate["passed"], slope_gate

assert all(x["passed"] for x in triangle_vector_parity), [x for x in triangle_vector_parity if not x["passed"]]

assert vector_fold_gate["passed"], vector_fold_gate

compact_mixed_parity=[]
for file in files:
    r,a=pcm(first["1x-hq-triangle-vector"]/file);r2,b=pcm(first["1x-hq-compact-mixed"]/file)
    assert r==r2 and a.shape==b.shape
    diff=b-a
    null=db(np.mean(diff*diff)/max(np.mean(a*a),1e-30));peak=float(np.max(abs(diff)))
    compact_mixed_parity.append(dict(file=str(file),relative_null_db=null,peak_abs=peak,passed=null<=-90 and peak<=2.e-5))
(out/"compact-mixed-parity.json").write_text(json.dumps(compact_mixed_parity,indent=2),encoding="utf-8")
assert all(x["passed"] for x in compact_mixed_parity), [x for x in compact_mixed_parity if not x["passed"]]
# Recheck the absolute target on the final candidate instead of assuming
# an aligned null alone is sufficient at very low alias levels.
final_raw=pathlib.Path("tone/tone-48000-81-3-1.wav")
final_fold=folded_bin(first["1x-hq-compact-mixed"]/final_raw,400,880)
final_raw_h=harmonic_relative(first["1x-hq-compact-mixed"]/final_raw,81,hs)
final_clean=harmonic_relative(first["1x-hq-compact-mixed"]/pathlib.Path("tone/tone-48000-81-3-0.wav"),81,[9,11])
final_gate=dict(raw_fold_dbc=final_fold,raw_fold_reduction_db=fold_old-final_fold,
    raw_harmonics=final_raw_h,raw_reference=ref_h,clean_harmonics=final_clean,
    clean_reference={r["harmonic"]:r["reference_dbc"] for r in triangle_gate})
final_gate["passed"]=fold_old-final_fold>=30 and final_fold<=-95 and max(abs(final_raw_h[h]-ref_h[h]) for h in hs)<=1 and all(
    abs(final_clean[r["harmonic"]]-r["reference_dbc"])<=1.0 and
    abs(r["previous_error_db"])-abs(final_clean[r["harmonic"]]-r["reference_dbc"])>=1.0 for r in triangle_gate)
(out/"compact-mixed-absolute-gate.json").write_text(json.dumps(final_gate,indent=2),encoding="utf-8")
assert final_gate["passed"],final_gate

# Same exact native DSP, only separating unrelated note-control dependencies.
note_dependency_parity=[]
for file in files:
    r,a=pcm(first["1x-hq-compact-mixed"]/file);r2,b=pcm(first["1x-hq-note-shared"]/file)
    assert r==r2 and a.shape==b.shape
    diff=b-a
    null=db(np.mean(diff*diff)/max(np.mean(a*a),1e-30));peak=float(np.max(abs(diff)))
    note_dependency_parity.append(dict(file=str(file),relative_null_db=null,peak_abs=peak,passed=null<=-90 and peak<=2.e-5))
(out/"note-dependency-parity.json").write_text(json.dumps(note_dependency_parity,indent=2),encoding="utf-8")
assert all(x["passed"] for x in note_dependency_parity), [x for x in note_dependency_parity if not x["passed"]]
note_fold=folded_bin(first["1x-hq-note-shared"]/final_raw,400,880)
note_raw_h=harmonic_relative(first["1x-hq-note-shared"]/final_raw,81,hs)
note_clean=harmonic_relative(first["1x-hq-note-shared"]/pathlib.Path("tone/tone-48000-81-3-0.wav"),81,[9,11])
note_gate=dict(raw_fold_dbc=note_fold,raw_fold_reduction_db=fold_old-note_fold,
    raw_harmonics=note_raw_h,raw_reference=ref_h,clean_harmonics=note_clean,
    clean_reference={r["harmonic"]:r["reference_dbc"] for r in triangle_gate})
note_gate["passed"]=fold_old-note_fold>=30 and note_fold<=-95 and max(abs(note_raw_h[h]-ref_h[h]) for h in hs)<=1 and all(
    abs(note_clean[r["harmonic"]]-r["reference_dbc"])<=1.0 and
    abs(r["previous_error_db"])-abs(note_clean[r["harmonic"]]-r["reference_dbc"])>=1.0 for r in triangle_gate)
(out/"note-dependency-absolute-gate.json").write_text(json.dumps(note_gate,indent=2),encoding="utf-8")
assert note_gate["passed"],note_gate

# Same exact native DSP, only separating unrelated note-control dependencies.
attack_dependency_parity=[]
for file in files:
    r,a=pcm(first["1x-hq-note-shared"]/file);r2,b=pcm(first["1x-hq-attack-shared"]/file)
    assert r==r2 and a.shape==b.shape
    diff=b-a
    null=db(np.mean(diff*diff)/max(np.mean(a*a),1e-30));peak=float(np.max(abs(diff)))
    attack_dependency_parity.append(dict(file=str(file),relative_null_db=null,peak_abs=peak,passed=null<=-90 and peak<=2.e-5))
(out/"attack-dependency-parity.json").write_text(json.dumps(attack_dependency_parity,indent=2),encoding="utf-8")
assert all(x["passed"] for x in attack_dependency_parity), [x for x in attack_dependency_parity if not x["passed"]]
attack_fold=folded_bin(first["1x-hq-attack-shared"]/final_raw,400,880)
attack_raw_h=harmonic_relative(first["1x-hq-attack-shared"]/final_raw,81,hs)
attack_clean=harmonic_relative(first["1x-hq-attack-shared"]/pathlib.Path("tone/tone-48000-81-3-0.wav"),81,[9,11])
attack_gate=dict(raw_fold_dbc=attack_fold,raw_fold_reduction_db=fold_old-attack_fold,
    raw_harmonics=attack_raw_h,raw_reference=ref_h,clean_harmonics=attack_clean,
    clean_reference={r["harmonic"]:r["reference_dbc"] for r in triangle_gate})
attack_gate["passed"]=fold_old-attack_fold>=30 and attack_fold<=-95 and max(abs(attack_raw_h[h]-ref_h[h]) for h in hs)<=1 and all(
    abs(attack_clean[r["harmonic"]]-r["reference_dbc"])<=1.0 and
    abs(r["previous_error_db"])-abs(attack_clean[r["harmonic"]]-r["reference_dbc"])>=1.0 for r in triangle_gate)
(out/"attack-dependency-absolute-gate.json").write_text(json.dumps(attack_gate,indent=2),encoding="utf-8")
assert attack_gate["passed"],attack_gate
