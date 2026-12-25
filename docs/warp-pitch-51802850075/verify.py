"""Independent artifact check, invoked with extracted warp-pitch-dependency directory."""
import pathlib,sys,csv,wave,hashlib,collections,numpy as np
root=pathlib.Path(sys.argv[1]);cases=(46,44,51,52,53,54,55,56,57,58)
def read(p):
 with p.open(newline="") as f:return list(csv.DictReader(f))
par={(r["suite"],int(r["rate"]),int(r["scenario"])):r for r in read(root/"parity.csv")}
assert len(par)==22
timed=0;counted=0;pcm=0;pool=collections.defaultdict(list)
for host in (48000,96000):
 for suite in ("original","negative"):
  expected=cases if suite=="original" else (54,)
  for tag in ("pass0-U","pass1-V","pass2-V","pass3-U","count-U","count-V"):
   f=root/f"{host}-{suite}-{tag}";count=tag.startswith("count")
   cb=read(f/"callbacks.csv");assert len(cb)==len(expected)
   for r in cb:
    sc=int(r["scenario"]);assert sc in expected
    for k,v in dict(rate=host,block=host//375,voices=16,notes=8,callbacks=2250,peak_active=24,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[k])==v,(host,suite,tag,sc,k)
    assert (int(r["peak_released"]),int(r["final_active"]),int(r["final_released"]))==((16,24,16) if sc<56 else (24,0,0))
    q,=f.glob(f"callback-trace-{host}-{host//375}-16-8-{sc}-0-*.csv");t=read(q);assert len(t)==2250
    assert sum(float(x["milliseconds"])>float(x["deadline_ms"]) for x in t)==int(r["misses"])
    if count:counted+=len(t);continue
    timed+=len(t);pool[suite,host,sc,tag[-1]]+=t
    with wave.open(str(f/f"render-0-8-{sc}.wav"),"rb") as w:
     assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(host,2,3,host*6)
     h=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
    p=par[suite,host,sc];assert h==p["expected"]==p[("U0","V1","V2","U3")[int(tag[4])]] and p["exact"]=="True"
    pcm+=1
assert (timed,counted,pcm)==(198000,99000,88)
for p in read(root/"pooled.csv"):
 q=pool[p["suite"],int(p["rate"]),int(p["scenario"]),p["mode"]]
 if p["group"]=="full_no_midi":q=[r for r in q if (r["active"],r["released"],r["midi_events"])==("24","16","0")]
 w=np.array([float(r["milliseconds"]) for r in q]);assert len(w)==int(p["n"])
 for k,v in dict(mean_ms=w.mean(),p50_ms=np.percentile(w,50),p95_ms=np.percentile(w,95),p99_ms=np.percentile(w,99),p999_ms=np.percentile(w,99.9),max_ms=w.max(),misses=(w>1000/375).sum()).items():assert abs(float(p[k])-v)<1e-8,(p,k,v)
pitch=read(root/"pitch-coverage.csv");assert len(pitch)==44
for r in pitch:
 host=int(r["rate"]);sc=int(r["scenario"]);n=6769664*(host//48000) if sc==54 else 0
 assert int(r["pitch_diff"])==n
 assert int(r["unknown_gate"])==(n if r["suite"]=="negative" else 0)
 assert {int(r[x]) for x in ("shared","prepared","qualified")}=={n if r["suite"]=="original" and r["mode"]=="V" else 0}
native=read(root/"native-counts.csv");assert len(native)==528
for r in native:
 if r["category"]=="QA_AGGREGATE_COUNTS":
  v=list(map(int,r["values"].split(",")));assert v[0] in (0,1) and v[1]>0 and v[-1]==0
for host in (48000,96000):
 for suite in ("original","negative"):
  for sc in (cases if suite=="original" else (54,)):
   for cat in set(r["category"] for r in native):
    u=[r["values"] for r in native if r["suite"]==suite and int(r["rate"])==host and int(r["scenario"])==sc and r["category"]==cat and r["mode"]=="U"]
    v=[r["values"] for r in native if r["suite"]==suite and int(r["rate"])==host and int(r["scenario"])==sc and r["category"]==cat and r["mode"]=="V"]
    if sc==54 and suite=="original" and cat in ("QA_FINE_LOCAL_COUNTS","QA_AMP_LOCAL_COUNTS","QA_AMP_DEMAND_COUNTS","QA_DRIVE_LOCAL_COUNTS"):continue
    assert u==v and len(u)==(2 if cat=="QA_AGGREGATE_COUNTS" else 1),(host,suite,sc,cat,u,v)
print("Verified",timed,"timed,",counted,"counted,",pcm,"exact PCM; pooled and pitch counts")
