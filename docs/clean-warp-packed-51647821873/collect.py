import csv,pathlib,collections,numpy as np
r=pathlib.Path("evidence/full/native-edge-quality/clean-warp-packed")
out=pathlib.Path("next/commit/docs/clean-warp-packed-51647821873")
def read(p):
 with p.open(newline="") as f:return list(csv.DictReader(f))
def save(p,rows):
 with p.open("w",newline="") as f:
  w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
def stats(rows):
 a=np.array([float(x["milliseconds"]) for x in rows]);c=np.array([float(x["thread_cycles"]) for x in rows]);d=8/3
 return dict(n=len(a),mean_ms=a.mean(),p50_ms=np.percentile(a,50),p95_ms=np.percentile(a,95),p99_ms=np.percentile(a,99),p999_ms=np.percentile(a,99.9),max_ms=a.max(),p999_slack_ms=d-np.percentile(a,99.9),worst_slack_ms=d-a.max(),misses=int((a>d).sum()),median_raw_cycles=np.median(c))
pooled=[];matched=[]
for rate in (48000,96000):
 for sc in (44,46):
  for mode in ("B","C"):
   combined=[]
   for k in (1,2):
    f=list((r/f"{mode}{k}-{rate}").glob(f"callback-trace-{rate}-{rate//375}-16-8-{sc}-0-*.csv"))
    assert len(f)==1,f
    rows=read(f[0]);assert len(rows)==2250
    combined+=rows
    groups=collections.defaultdict(list)
    for t in rows:groups[(t["active"],t["released"],t["midi_events"])].append(t)
    for key,rs in groups.items():
     late=[t for t in rs if float(t["milliseconds"])>8/3]
     peers=[t for t in rs if float(t["milliseconds"])<=8/3]
     if late:
      def med(rs,k):return np.median([float(t[k]) for t in rs]) if rs else None
      matched.append(dict(rate=rate,scenario=sc,mode=mode,repeat=k,active=key[0],released=key[1],midi_events=key[2],miss=len(late),on_time=len(peers),miss_median_wall=med(late,"milliseconds"),peer_median_wall=med(peers,"milliseconds"),miss_median_raw_cycles=med(late,"thread_cycles"),peer_median_raw_cycles=med(peers,"thread_cycles")))
   for group,rs in (("all",combined),("full", [t for t in combined if t["active"]=="24" and t["released"]=="16" and t["midi_events"]=="0"])):
    pooled.append(dict(rate=rate,scenario=sc,mode=mode,group=group,**stats(rs)))
save(out/"pooled.csv",pooled);save(out/"matched-miss-groups.csv",matched)
print("rows",len(pooled),len(matched))
for row in pooled:
 if row["group"]=="all":print(row)
