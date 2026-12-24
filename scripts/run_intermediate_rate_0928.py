"""Controlled research of the existing 2x test route. Never a release gate."""
import csv, json, math, os, pathlib, platform, subprocess, wave
import numpy as np
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exe=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exe)==1,exe
out=pathlib.Path("release/native-edge-quality/intermediate-rate").resolve()
out.mkdir(parents=True,exist_ok=True)
first={};passes=[];pairs={}
suite=("COMPACT","TRIANGLE","TRIANGLE_MOTION","COMPACT_MIXED","NOTE_DEPENDENCY","ATTACK_DEPENDENCY","LEGACY_LOD")
base_env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
for x in suite:base_env["INFINITY_"+x+"_SUITE"]="1"
base_env["INFINITY_EDGE_EXPERIMENT"]="1"
# Both use the original legacy oscillator/filter/oversampling implementation.
# No guard specialization, native edge, rate-dependent QA default or stage clocks.
def env_for(audio):
    env=base_env.copy()
    if not audio:env["INFINITY_RATE_NO_AUDIO"]="1"
    return env
for i,factor in enumerate((4,2,2,4)):
    folder=out/f"pass{i}-{factor}x"
    folder.mkdir(exist_ok=True)
    capture=factor not in first
    if capture:first[factor]=folder
    subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),str(factor)],check=True,env=env_for(capture))
    with (folder/"callbacks.csv").open() as f:rows=list(csv.DictReader(f))
    assert len(rows)==33,(factor,len(rows))
    assert sum(int(r["callbacks"]) for r in rows)==44037
    for r in rows:
        key=tuple(r[k] for k in ("rate","block","voices","notes","scenario","wave","detune"))
        assert all(int(r[k])==0 for k in ("new_calls","new_bytes","delete_calls")),(key,factor,"allocations")
        if int(r["scenario"]) in (23,37,38,39,40,41,42,43,44,45):
            assert int(r["peak_active"])==24 and int(r["peak_released"])==16,(key,factor,"overlap")
        pairs.setdefault(key,{}).setdefault(factor,[]).append(r)
    passes.append({"factor":factor,"pass":i,"cases":rows})
def save(filename,rows):
    assert rows
    with (out/filename).open("w",newline="") as f:
        keys=list(dict.fromkeys(k for row in rows for k in row))
        writer=csv.DictWriter(f,fieldnames=keys);writer.writeheader();writer.writerows(rows)
save("paired-callbacks.csv",[dict(factor=p["factor"],pass_number=p["pass"],**r) for p in passes for r in p["cases"]])
summary=[]
for key,by in sorted(pairs.items()):
    assert set(by)=={2,4} and all(len(v)==2 for v in by.values())
    counts=[int(r["callbacks"]) for v in by.values() for r in v];assert len(set(counts))==1
    for factor,rows in sorted(by.items()):
        summary.append(dict(zip(("rate","block","voices","notes","scenario","wave","detune"),key),
          factor=factor,callbacks=sum(int(r["callbacks"]) for r in rows),misses=sum(int(r["misses"]) for r in rows),
          mean_ms=sum(float(r["mean_ms"]) for r in rows)/2,
          **{f"worst_repeat_{k}":max(float(r[k]) for r in rows) for k in ("p50_ms","p95_ms","p99_ms","p999_ms","max_ms")},
          deadline_ms=float(rows[0]["deadline_ms"]),min_p999_slack_ms=min(float(r["p999_slack_ms"]) for r in rows),
          min_worst_slack_ms=min(float(r["worst_slack_ms"]) for r in rows)))
save("paired-summary.csv",summary)

def db(x):
    return 10 * math.log10(max(float(x), 1e-30))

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
    result = {"rms_dbfs": db(power), "peak_dbfs": db(np.max(x*x)), "crest_db": db(np.max(x*x)/power),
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


files=sorted(p.relative_to(first[4]) for p in first[4].rglob("*.wav"))
assert len(files)==146 and files==sorted(p.relative_to(first[2]) for p in first[2].rglob("*.wav"))
audio=[]
for file in files:
    r,x=pcm(first[4]/file);r2,y=pcm(first[2]/file)
    assert r==r2 and x.shape==y.shape and np.isfinite(x).all() and np.isfinite(y).all(),file
    old,cur=audio_metrics(first[4]/file),audio_metrics(first[2]/file)
    for factor,m in ((4,old),(2,cur)):
        bands=m.pop("relative_band_db")
        audio.append(dict(file=str(file),factor=factor,rate=r,frames=len(x),
          **m,**{"band_"+k:v for k,v in bands.items()}))
save("stress-tone-metrics.csv",audio)
flags=[]
for a,b in zip(audio[::2],audio[1::2]):
    assert a["file"]==b["file"]
    row={"file":a["file"]}
    for key,threshold in (("rms_dbfs",1),("mono_energy_relative_db",1),("stereo_corr",.08),("band_120-500",1),("band_2000-8000",1),("band_8000-16000",1)):
        row[key+"_delta"]=b[key]-a[key];row[key+"_flag"]=abs(b[key]-a[key])>threshold
    flags.append(row)
save("stress-tone-review.csv",flags)
# Real stationary probes at both host rates. 4x 96k is a comparative
# reference, not an ideal bandlimited oracle. The 2x 96k pair also gives
# an equal-internal-rate comparison with 4x 48k (different decimator/host).
for factor in (4,2):
    target=out/f"warp-{factor}x"
    target.mkdir()
    env=env_for(True);env["INFINITY_WARP_REFERENCE_ONLY"]="1"
    subprocess.run([str(exe[0]),"--rate-architecture-0928",str(target),str(factor)],env=env,check=True)
    assert len(list((target/"warp-reference").glob("*.wav")))==168
def warp_metrics(path,f0):
    with wave.open(str(path),"rb") as f:
        r=f.getframerate()
        assert f.getsampwidth()==3 and f.getnchannels()==2
        q=np.frombuffer(f.readframes(f.getnframes()),dtype=np.uint8).reshape(-1,3).astype(np.int32)
        x=(q[:,0]|q[:,1]<<8|q[:,2]<<16)
        x=((x^0x800000)-0x800000).reshape(-1,2)/8388608.
    assert len(x)>=r and np.isfinite(x).all()
    x=x[-r:]
    rms=float(np.mean(x*x));assert rms>1e-16
    p=np.sum(abs(np.fft.rfft(x*np.hanning(r)[:,None],axis=0))**2,axis=1)
    hz=np.arange(len(p))
    band=(hz>=20)&(hz<=20000)
    harmonic=np.zeros(len(p),dtype=bool)
    powers=[]
    for h in range(1, int(20000/f0)+1):
        bins=abs(hz-h*f0)<=2
        harmonic|=bins
        powers.append(float(p[bins].sum()))
    # Fundamental may be suppressed by modulation or filtering. Record
    # both absolute normalized power to total in-band and relative harmonic
    # values, not only a dBc ratio. Coincident folded harmonics are invisible.
    total=float(p[band].sum());assert total>1e-16
    harmonic_power=float(p[band&harmonic].sum())
    nonharmonic=float(p[band&~harmonic].sum())
    bands=[(20,120),(120,500),(500,2000),(2000,8000),(8000,16000),(16000,20001)]
    # Locate strongest in-band bin, and maximum near expected spacing
    # (may be suppressed by sub-FM). Do not call all residual energy alias.
    dominant_bin=int(np.argmax(np.where(band,p,0.)))
    near=(hz>=max(20,f0-10))&(hz<=f0+10)
    spacing_bin=int(np.argmax(np.where(near,p,0.)))
    peak=float(np.max(abs(x)))
    l,rr=x.T
    corr=float(np.dot(l,rr)/(max(1e-30,np.dot(l,l)*np.dot(rr,rr))**.5))
    return dict(rms_dbfs=db(rms),peak_dbfs=db(peak*peak),crest_db=db(peak*peak/rms),stereo_corr=corr,
        max_sample_step=float(np.max(abs(np.diff(x,axis=0)))),dominant_bin_hz=dominant_bin,spacing_peak_bin_hz=spacing_bin,spacing_peak_relative_db=db(p[spacing_bin]/total),
        nonharmonic_relative_db=db(nonharmonic/max(harmonic_power,1e-30)),
        **{f"band_{a}_{b}_relative_db":db(p[(hz>=a)&(hz<b)].sum()/total) for a,b in bands}),powers,total
rows=[];harmonics=[]
for note in (57,69,81):
 for shape in (0,37):
  for clean in (0,1):
   for test in range(7):
    f0=440*2**((note-69)/12)
    if test==4:f0/=2
    for factor,rate in ((4,96000),(4,48000),(2,96000),(2,48000)):
      path=out/f"warp-{factor}x"/"warp-reference"/f"probe-{rate}-{note}-{shape}-{clean}-{test}.wav"
      m,p,total=warp_metrics(path,f0)
      row=dict(note=note,shape=shape,clean=clean,probe=test,factor=factor,rate=rate,nominal_spacing_hz=f0,**m);rows.append(row)
      for h,power in enumerate(p,1):
       harmonics.append(dict(note=note,shape=shape,clean=clean,probe=test,factor=factor,rate=rate,harmonic=h,hz=f0*h,relative_inband_db=db(power/total),relative_fundamental_db=db(power/max(p[0],1e-30))))
assert len(rows)==336
save("warp-reference-metrics.csv",rows)
save("warp-reference-harmonics.csv",harmonics)
(out/"intermediate-rate-report.json").write_text(json.dumps({"system":platform.platform(),"processor":platform.processor(),
"passes":passes,"paired":summary,"stress_tone_metrics":audio,"review":flags,"warp_metrics":rows,
"limitations":["Existing 2x route is explicitly enabled only by this diagnostic CLI. Production defaults remain 4x, native-rate and guarded LOD disabled in both comparisons.",
"Full original 33 cases/146 audio fixtures retained, 336 actual stationary probes. No claim of same output at different internal rates, no audio null or subjective equivalence.",
"Stationary energy outside nominal harmonic bins is not a complete alias decomposition. 96k-host 4x is a reference not ideal; coincident folds are not separated.",
"Timing ABBA same binary, zero tracked allocations and full overlap asserted. Wall misses are not explained away by raw thread cycles. This separate research is not a release qualification; no original release gate is replaced. No DAW or listening." ]},indent=2))
print(f"Research only: {len(summary)} paired timing rows, {len(audio)} stress and tone metrics, {len(rows)} warp metrics, {len(harmonics)} harmonic rows.")
