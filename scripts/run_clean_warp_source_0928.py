"""Research-only clean saw mirror/PWM source: paired native CPU, coverage, spectra."""
import csv, hashlib, json, math, os, pathlib, re, subprocess, wave
import numpy as np
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exes=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exes)==1,exes
out=pathlib.Path("release/native-edge-quality/clean-warp-source").resolve()
out.mkdir(parents=True,exist_ok=True)
def run(name,factor,probe=False,stationary=False,count=False):
    dest=out/name;dest.mkdir()
    env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
    env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1")
    env["INFINITY_WARP_REFERENCE_ONLY" if stationary else "INFINITY_CLEAN_WARP_SUITE"]="1"
    if probe:env["INFINITY_CLEAN_WARP_PROBE"]="1"
    if count:env["INFINITY_COUNT_CLEAN_WARP_PROBE"]="1";env["INFINITY_RATE_NO_AUDIO"]="1"
    with (dest/"native-run.log").open("w",encoding="utf8") as log:
        result=subprocess.run([str(exes[0]),"--rate-architecture-0928",str(dest),str(factor)],env=env,stdout=log,stderr=subprocess.STDOUT)
    if result.returncode: print((dest/"native-run.log").read_text(errors="replace")[-12000:]);result.check_returncode()
    return dest
def read_rows(path):
    with path.open(newline="") as f:return list(csv.DictReader(f))
def save(name,rows):
    assert rows,name
    with (out/name).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def db(x):return 10*math.log10(max(float(x),1e-30))
def read_wav(path):
    with wave.open(str(path),"rb") as f:
        rate=f.getframerate();n=f.getnframes();assert f.getsampwidth()==3 and f.getnchannels()==2
        pcm=f.readframes(n)
    q=np.frombuffer(pcm,dtype=np.uint8).reshape(-1,3).astype(np.int32)
    x=(q[:,0]|q[:,1]<<8|q[:,2]<<16)
    return rate,((x^0x800000)-0x800000).reshape(-1,2)/8388608.,hashlib.sha256(pcm).hexdigest()
def general(x,rate):
    rms=float(np.mean(x*x));assert rms>1e-16
    peak=float(np.max(abs(x)))
    l,r=x.T
    p=np.sum(abs(np.fft.rfft(x*np.hanning(len(x))[:,None],axis=0))**2,axis=1)
    hz=np.fft.rfftfreq(len(x),1/rate);band=(hz>=20)&(hz<=20000)
    total=float(p[band].sum());assert total>0
    bands=[(20,120),(120,500),(500,2000),(2000,8000),(8000,16000),(16000,20001)]
    m=dict(rms_dbfs=db(rms),peak_dbfs=db(peak*peak),crest_db=db(peak*peak/rms),
           mono_dbfs=db(np.mean(((l+r)*.5)**2)),stereo_corr=float(np.dot(l,r)/max(1e-30,np.dot(l,l)*np.dot(r,r))**.5),
           max_sample_step=float(np.max(abs(np.diff(x,axis=0)))),
           **{f"band_{a}_{b}_relative_db":db(p[(hz>=a)&(hz<b)].sum()/total) for a,b in bands})
    return m,p,hz,total,band
callbacks=[];stress=[];group_rows=[]
for label,factor,probe in (("A1",1,False),("B1",1,True),("B2",1,True),("A2",1,False),("reference4x",4,False)):
    folder=run(label,factor,probe)
    rows=read_rows(folder/"callbacks.csv")
    assert len(rows)==2 and {int(r["scenario"]) for r in rows}=={44,46}
    for r in rows:
        sc=int(r["scenario"])
        for k,expected in dict(rate=48000,block=128,voices=16,notes=8,wave=0,callbacks=2250,peak_active=24,peak_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[k])==expected,(label,k,r)
        callbacks.append(dict(pass_id=label,factor=factor,candidate=probe,**r))
        files=list(folder.glob(f"callback-trace-48000-128-16-8-{sc}-0-*.csv"));assert len(files)==1
        trace=read_rows(files[0]);assert len(trace)==2250
        peers=[t for t in trace if int(t["active"])==24 and int(t["released"])==16 and int(t["midi_events"])==0]
        assert len(peers)>=2000,(label,sc,len(peers))
        times=np.array([float(t["milliseconds"]) for t in peers]);cycles=np.array([float(t["thread_cycles"]) for t in peers])
        group_rows.append(dict(pass_id=label,scenario=sc,full_no_midi=len(peers),mean_ms=times.mean(),p50_ms=np.percentile(times,50),p95_ms=np.percentile(times,95),p99_ms=np.percentile(times,99),p999_ms=np.percentile(times,99.9),max_ms=times.max(),misses=int((times>128/48).sum()),median_raw_cycles=np.median(cycles)))
        rate,x,digest=read_wav(folder/f"render-0-8-{sc}.wav");assert rate==48000 and len(x)==288000
        m,*_=general(x,rate);stress.append(dict(pass_id=label,scenario=sc,rate=rate,pcm_sha256=digest,**m))
save("callbacks.csv",callbacks);save("full-overlap-no-midi.csv",group_rows);save("stress-audio-metrics.csv",stress)
coverage=run("B-coverage",1,True,count=True)
counts=[]
for sc,a,b,c,d in re.findall(r"CLEAN_WARP_ROUTE_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+)",(coverage/"native-run.log").read_text(errors="replace")):
    counts.append(dict(scenario=int(sc),mirror_scalar=int(a),pwm_scalar=int(b),mirror_full16=int(c),pwm_full16=int(d)))
assert {r["scenario"] for r in counts}=={44,46} and len(counts)==2
assert all(r["mirror_full16"]>1_000_000 and r["pwm_full16"]>1_000_000 for r in counts),counts
save("coverage.csv",counts)
# Explicit actual rate references for same isolated stationary fixture. 1x modes same binary.
folders={}
for label,factor,probe in (("A-stationary",1,False),("B-stationary",1,True),("4x-stationary",4,False)):
    folders[label]=run(label,factor,probe,stationary=True)/"warp-reference"
    assert len(list(folders[label].glob("*.wav")))==84*(2 if factor==4 else 1)
metrics=[];harmonics=[];parity=[]
for note in (57,69,81):
 for shape in (0,37):
  for clean in (0,1):
   for test in range(7):
    f0=440*2**((note-69)/12)/(2 if test==4 else 1)
    hashes={}
    for label,rate in (("A-stationary",48000),("B-stationary",48000),("4x-stationary",48000),("4x-stationary",96000)):
        r,x,digest=read_wav(folders[label]/f"probe-{rate}-{note}-{shape}-{clean}-{test}.wav")
        assert r==rate and len(x)==rate*5//4
        if label!="4x-stationary":hashes[label]=digest
        m,p,hz,total,band=general(x[-rate:],rate)
        mask=np.zeros(len(p),dtype=bool);powers=[]
        for h in range(1,int(20000/f0)+1):
            bins=abs(hz-h*f0)<=2;mask|=bins;powers.append(float(p[bins].sum()))
        ident=dict(mode=label,rate=rate,note=note,shape=shape,clean=clean,probe=test)
        metrics.append(dict(**ident,**m,nonharmonic_relative_db=db(p[band&~mask].sum()/max(p[band&mask].sum(),1e-30))))
        for h,power in enumerate(powers,1):
            harmonics.append(dict(**ident,harmonic=h,hz=h*f0,relative_inband_db=db(power/total),relative_fundamental_db=db(power/max(powers[0],1e-30))))
    intended=shape==0 and clean==1 and test in (2,3)
    equal=hashes["A-stationary"]==hashes["B-stationary"]
    parity.append(dict(note=note,shape=shape,clean=clean,probe=test,intended=intended,exact_pcm=equal,baseline_sha256=hashes["A-stationary"],candidate_sha256=hashes["B-stationary"]))
save("stationary-metrics.csv",metrics);save("stationary-harmonics.csv",harmonics);save("stationary-native-parity.csv",parity)
(out/"report.json").write_text(json.dumps(dict(callbacks=callbacks,overlap=group_rows,coverage=counts,stress_metrics=stress,
    stationary_metrics=len(metrics),stationary_harmonic_rows=len(harmonics),untouched_pairs=sum(not p["intended"] for p in parity),
    untouched_exact=sum(not p["intended"] and p["exact_pcm"] for p in parity),
    intended_changed=sum(p["intended"] and not p["exact_pcm"] for p in parity),
    limitations=["Explicit research only; no release or installer, no CTest/factory gate inferred.",
       "Same binary native HQ A/B/B/A, separate original4x reference; raw cycle counters not actual thread CPU.",
       "Held detune and warp vs block-automated amounts/detune and note-local retrigger LFO, no arbitrary sample-offset warp claim.",
       "Frozen local piecewise waveform antialiasing is approximate for moving edges. Stationary renders do not establish moving alias isolation or hearing.",
       "No music/listening claim; isolated stationary tones and engineering chord stress fixtures, 96k-host4x not alias-free truth. No audio null across rate.",
       "Full16 vector call counts from separate untimed qualification; actual end-to-end callback remains the gate." ]),indent=2))
assert all(p["exact_pcm"] for p in parity if not p["intended"]), "unintended stationary PCM changed"
assert all(not p["exact_pcm"] for p in parity if p["intended"]), "intended stationary route not exercised"
print("Clean warp source research completed; no release claim.")
