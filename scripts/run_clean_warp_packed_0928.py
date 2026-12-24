"""Research-only exact packed interpolation optimization for clean warp."""
import csv, hashlib, json, math, os, pathlib, re, subprocess, wave
import numpy as np
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exes=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exes)==1,exes
out=pathlib.Path("release/native-edge-quality/clean-warp-packed").resolve()
out.mkdir(parents=True,exist_ok=True)
def run(name,factor,probe=False,stationary=False,count=False,optimized=False,host=48000):
    dest=out/name;dest.mkdir()
    env={k:v for k,v in os.environ.items() if not k.startswith("INFINITY_")}
    env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1")
    env["INFINITY_WARP_REFERENCE_ONLY" if stationary else "INFINITY_CLEAN_WARP_SUITE"]="1"
    if probe:env["INFINITY_CLEAN_WARP_PROBE"]="1"
    if optimized:env["INFINITY_CLEAN_WARP_OPT"]="1"
    if host==96000:env["INFINITY_CLEAN_WARP_HOST96"]="1"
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
callbacks=[];stress=[];groups=[];counts=[];parity=[]
def collect(folder,host,label,factor,optimized):
    block=host//375
    rows=read_rows(folder/"callbacks.csv")
    assert len(rows)==2 and {int(r["scenario"]) for r in rows}=={44,46}
    for r in rows:
        sc=int(r["scenario"])
        for k,expected in dict(rate=host,block=block,voices=16,notes=8,wave=0,callbacks=2250,peak_active=24,peak_released=16,new_calls=0,new_bytes=0,delete_calls=0).items():
            assert int(r[k])==expected,(host,label,k,r)
        callbacks.append(dict(pass_id=label,factor=factor,optimized=optimized,**r))
        files=list(folder.glob(f"callback-trace-{host}-{block}-16-8-{sc}-0-*.csv"));assert len(files)==1
        trace=read_rows(files[0]);assert len(trace)==2250
        peers=[t for t in trace if int(t["active"])==24 and int(t["released"])==16 and int(t["midi_events"])==0]
        assert len(peers)>=2000,(host,label,sc,len(peers))
        times=np.array([float(t["milliseconds"]) for t in peers]);cycles=np.array([float(t["thread_cycles"]) for t in peers])
        groups.append(dict(rate=host,pass_id=label,scenario=sc,full_no_midi=len(peers),mean_ms=times.mean(),p50_ms=np.percentile(times,50),p95_ms=np.percentile(times,95),p99_ms=np.percentile(times,99),p999_ms=np.percentile(times,99.9),max_ms=times.max(),misses=int((times>1000*block/host).sum()),median_raw_cycles=np.median(cycles)))
        rate,x,digest=read_wav(folder/f"render-0-8-{sc}.wav");assert rate==host and len(x)==6*host
        m,*_=general(x,rate);stress.append(dict(pass_id=label,scenario=sc,rate=rate,pcm_sha256=digest,**m))
for host in (48000,96000):
    for label,optimized in (("B1",False),("C1",True),("C2",True),("B2",False)):
        folder=run(f"{label}-{host}",1,True,optimized=optimized,host=host)
        collect(folder,host,label,1,optimized)
    for sc in (44,46):
        rows=[r for r in stress if r["rate"]==host and r["scenario"]==sc]
        assert len(rows)==4 and len({r["pcm_sha256"] for r in rows})==1, (host,sc,"nonidentical stress")
        for r in rows:
            parity.append(dict(kind="stress",rate=host,case=sc,pass_id=r["pass_id"],sha256=r["pcm_sha256"],exact=True))
    for label,optimized in (("B",False),("C",True)):
        coverage=run(f"{label}-coverage-{host}",1,True,count=True,optimized=optimized,host=host)
        log=(coverage/"native-run.log").read_text(errors="replace")
        assert re.findall(r"CLEAN_WARP_OPT_SELECTED,(\d+)",log)==[str(int(optimized))]*2
        rows=re.findall(r"CLEAN_WARP_ROUTE_COUNTS,(\d+),(\d+),(\d+),(\d+),(\d+)",log)
        assert len(rows)==2 and {int(r[0]) for r in rows}=={44,46}
        for sc,a,b,c,d in rows:
            assert int(c)>1_000_000 and int(d)>1_000_000
            counts.append(dict(rate=host,mode=label,scenario=int(sc),mirror_scalar=int(a),pwm_scalar=int(b),mirror_full16=int(c),pwm_full16=int(d)))
    for sc in (44,46):
        b,c=[x for x in counts if x["rate"]==host and x["scenario"]==sc]
        assert all(b[k]==c[k] for k in ("mirror_scalar","pwm_scalar","mirror_full16","pwm_full16"))
# Higher-host-rate 4x stress reference, not used as paired CPU evidence and not a null/alias reference.
folder=run("reference4x-96000",4,False,host=96000);collect(folder,96000,"reference4x",4,False)
# Keep raw captures and metrics; same stationary fixture used on the previous research.
b=run("B-stationary",1,True,stationary=True)/"warp-reference"
c=run("C-stationary",1,True,stationary=True,optimized=True)/"warp-reference"
names=sorted(x.name for x in b.glob("*.wav"));assert len(names)==84 and names==sorted(x.name for x in c.glob("*.wav"))
stationary=[]
for name in names:
    r1,x1,h1=read_wav(b/name);r2,x2,h2=read_wav(c/name)
    assert r1==r2==48000 and len(x1)==len(x2)==r1*5//4
    assert h1==h2,(name,"stationary PCM mismatch")
    stationary.append(dict(file=name,rate=r1,frames=len(x1),baseline_sha256=h1,candidate_sha256=h2,exact=True))
save("callbacks.csv",callbacks);save("full-overlap-no-midi.csv",groups);save("stress-audio-metrics.csv",stress)
save("coverage.csv",counts);save("stress-parity.csv",parity);save("stationary-parity.csv",stationary)
(out/"report.json").write_text(json.dumps(dict(callbacks=callbacks,groups=groups,coverage=counts,stress_metrics=stress,
    stress_exact_rows=len(parity),stationary_exact_pairs=len(stationary),limitations=[
        "Research only; exact PCM comparison is to earlier experimental analytic clean warp, NOT a production-equivalence claim.",
        "Same binary B/C/C/B at each host48/96k, both full16x2 and 24 active incl16 release. Raw cycles not actual thread CPU.",
        "4x96k higher-host-rate stress is a separate reference; host-rate modulation/smoothing and decimation differ. No audio null or subjective listening.",
        "Frozen instantaneous event approximation is unchanged; moving nonlinear or other waveform/FM/scan quality remains unresolved.",
        "Original full production regression, preset and CPU/sound requirements unchanged."]),indent=2))
print("Clean warp packed exact research completed, not a release test.")
