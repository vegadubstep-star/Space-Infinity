"""Offline evidence from failed run's *actual* first pass, not recreated frames.
Usage: collect.py <profile-output-dir> <previous-48000-F2-dir> <output-dir>
"""
import collections,csv,hashlib,pathlib,sys,wave
import numpy as np
raw,previous,out=map(pathlib.Path,sys.argv[1:]);out.mkdir(exist_ok=True,parents=True)
def rows(p):
    with p.open(newline="") as f:return list(csv.DictReader(f))
def save(p,d):
    with p.open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(d[0]));w.writeheader();w.writerows(d)
stats=[];parity=[]
for f in sorted(raw.glob("stage-callback-*.csv")):
    sc=int(f.name.split("-")[-5])
    records=rows(f);assert len(records)==2250
    key=lambda r:tuple(r[k] for k in ("host_total_calls","render_setup_calls","sample_loop_calls","render_after_calls"))
    assert collections.Counter(map(key,records))=={("1","2","2","2"):2250}
    full=[r for r in records if (r["active"],r["released"],r["midi_events"])==("24","16","0")]
    assert len(full)==2111
    assert all(int(r[k])==0 for r in records for k in ("clean_mirror16_route_calls","clean_pwm16_route_calls","warp_lookup_nested_calls"))
    for cohort,g in (("all",records),("full24_16_no_midi",full)):
        wall=np.array([float(r["wall_ms"]) for r in g])
        stats.append(dict(scenario=sc,cohort=cohort,count=len(g),mean_ms=wall.mean(),p50_ms=np.percentile(wall,50),p95_ms=np.percentile(wall,95),
            p99_ms=np.percentile(wall,99),p999_ms=np.percentile(wall,99.9),max_ms=wall.max(),misses=int((wall>128/48).sum()),deadline_ms=128/48,
            host_calls=1,render_setup_calls=2,sample_loop_calls=2,render_after_calls=2,
            **{k+"_median_ms":np.median([int(r[k+"_ns"]) for r in g])/1e6 for k in ("host_total","render_setup","sample_loop","render_after")}))
    def pcm(p):
        with wave.open(str(p),"rb") as a:
            return (a.getframerate(),a.getnchannels(),a.getsampwidth(),a.getnframes()),hashlib.sha256(a.readframes(a.getnframes())).hexdigest()
    name=f"render-0-8-{sc}.wav";a,b=pcm(raw/name),pcm(previous/name)
    assert a==b and a[0]==(48000,2,3,288000)
    parity.append(dict(scenario=sc,actual_pcm_sha256=a[1],prior_F_pcm_sha256=b[1],exact=True))
save(out/"actual-first-pass-groups.csv",stats);save(out/"previous-F-parity.csv",parity)
