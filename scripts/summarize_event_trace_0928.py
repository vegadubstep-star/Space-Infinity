"""Compare note-event callbacks versus steady-state and full release overlap.
Draft analysis; requires actual native trace outputs from the same harness."""
from pathlib import Path
import csv,json,statistics as s,math,sys
root=Path(sys.argv[1]);before=sorted((root/'before').glob("callback-trace-*.csv"));after={p.name:p for p in (root/'after').glob("callback-trace-*.csv")}
assert before and set(p.name for p in before)==set(after)
def stats(rows):
 times=sorted(float(r['milliseconds']) for r in rows)
 if not times:return {"count":0}
 q=lambda p:times[max(0,math.ceil(len(times)*p)-1)]
 return dict(count=len(times),mean=s.mean(times),p95=q(.95),p99=q(.99),p999=q(.999),max_ms=times[-1],misses=sum(float(r['milliseconds'])>float(r['deadline_ms']) for r in rows))
report=[]
for p in before:
 a=list(csv.DictReader(p.open()));b=list(csv.DictReader(after[p.name].open()))
 assert len(a)==len(b) and all(x["index"]==y["index"] and x["midi_events"]==y["midi_events"] for x,y in zip(a,b))
 # Counts may legitimately differ only if intentional voice changes; retain evidence.
 categories={}
 for name,choose in (("note_events",lambda r:int(r["midi_events"])>0),
                     ("steady_no_events",lambda r:int(r["midi_events"])==0),
                     ("overlap_no_events",lambda r:int(r["midi_events"])==0 and int(r["released"])>0),
                     ("max_polyphony",lambda r:int(r["active"])==24)):
  categories[name]={which:stats([r for r in rows if choose(r)]) for which,rows in (("before",a),("after",b))}
 report.append(dict(file=p.name,categories=categories,voice_counts_equal=all(x["active"]==y["active"] and x["released"]==y["released"] for x,y in zip(a,b))))
(root/"callback-event-trace-comparison.json").write_text(json.dumps(report,indent=2))
