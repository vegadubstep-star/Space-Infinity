"""Same-binary rate comparison. Diagnostic only; never package a release."""
import csv, json, math, os, pathlib, platform, subprocess, sys, wave
import numpy as np

root = pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
names = {"Space Infinity Smoke", "SpaceInfinitySmoke", "Space Infinity Smoke.exe", "SpaceInfinitySmoke.exe"}
executables = [p.resolve() for p in root.rglob("*") if p.is_file() and p.name in names]
assert len(executables) == 1, executables
out = pathlib.Path("release/rate-architecture").resolve()
out.mkdir(parents=True, exist_ok=True)
order = [4, 2, 1, 1, 2, 4]  # paired mirrored order, same binary and runner
cases = {}
first = {}
for index, factor in enumerate(order):
    folder = out / f"pass{index}-{factor}x"
    folder.mkdir(exist_ok=True)
    env = os.environ.copy()
    if factor in first:
        env["INFINITY_RATE_NO_AUDIO"] = "1"
    else:
        env.pop("INFINITY_RATE_NO_AUDIO", None)
        first[factor] = folder
    subprocess.run([str(executables[0]), "--rate-architecture-0928", str(folder), str(factor)], check=True, env=env)
    with (folder / "callbacks.csv").open(newline="") as f:
        rows = list(csv.DictReader(f))
    assert len(rows) == 19, (factor, len(rows))
    for row in rows:
        key = tuple(row[k] for k in ("rate", "block", "voices", "notes", "scenario", "wave", "detune"))
        cases.setdefault(key, {}).setdefault(factor, []).append(row)

def db(x):
    return 10 * math.log10(max(float(x), 1e-30))

summary = []
for key, by_factor in sorted(cases.items()):
    assert set(by_factor) == {1, 2, 4} and all(len(v) == 2 for v in by_factor.values()), key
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
    return {"rms_dbfs": db(power), "peak_dbfs": db(np.max(x*x)),
            "mono_energy_relative_db": db(np.mean(mid*mid)/power),
            "side_energy_relative_db": db(np.mean(side*side)/power),
            "stereo_corr": float(np.dot(l,r)/max(np.linalg.norm(l)*np.linalg.norm(r),1e-30)),
            "centroid_hz": float(np.dot(bins,spec)/total), "relative_band_db": bands,
            "max_sample_step": float(np.max(abs(np.diff(x,axis=0))))}

audio = []
files = sorted(p.relative_to(first[4]) for p in first[4].rglob("*.wav"))
assert files, "missing reference WAVs"
for factor in (1,2):
    assert sorted(p.relative_to(first[factor]) for p in first[factor].rglob("*.wav")) == files
for file in files:
    ref = audio_metrics(first[4]/file)
    alternatives = {}
    for factor in (1,2):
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

report = {"diagnostic_only":True,"machine":platform.platform(),"processor":platform.processor(),
          "order":order,"cases":summary,"audio":audio,
          "limitations":["Hosted CPU timing is not a studio baseline.",
                         "Relative spectral band metrics are not aliasing measurements or human listening.",
                         "1x/2x are full-core diagnostic paths, not the final selective nonlinear DSP architecture.",
                         "No rate mode is approved for release by this script."]}
(out/"rate-report.json").write_text(json.dumps(report,indent=2), encoding="utf-8")
for factor in (4,2,1):
    print(f"{factor}x: deadline-passing cases {sum(row['factors'][factor]['deadline_pass'] for row in summary)}/{len(summary)}; "
          f"headroom cases {sum(row['factors'][factor]['headroom_pass'] for row in summary)}/{len(summary)}; "
          f"misses {sum(row['factors'][factor]['misses'] for row in summary)}")
print("Audio review flags: ", {factor: sum(bool(row["alternatives"][factor]["review_flags"]) for row in audio) for factor in (1,2)})
