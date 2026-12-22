"""Summarise actual C15 Windows ABBA, event traces and native sample output.
Run with path to verified realtime directory. No benchmarks are fabricated.
"""
import csv,json,statistics as st,sys,collections as co
from pathlib import Path
base=Path(sys.argv[1])
def read(p):return list(csv.DictReader(open(p,newline='')))
keys=['rate','block','voices','notes','scenario','wave','detune']
# Matched consecutive trials per binary, no combining different runners.
out=[]
for kind in ['before','after']:
    ds=[read(f/'callbacks.csv') for f in sorted((base/'interleaved').iterdir()) if f.is_dir() and f.name.endswith('-'+kind)]
    assert len(ds)==2
    maps=[{tuple(x[k] for k in keys):x for x in d} for d in ds]
    assert maps[0].keys()==maps[1].keys()
    for key in maps[0]:
        rate,block,taps,notes,scenario,wave,detune=key
        if taps!='16' or notes!='8' or scenario not in {'0','2','13','23'}:continue
        t=[m[key] for m in maps]
        row=dict(zip(keys,key));row['binary']=kind
        for m in ['mean_ms','p50_ms','p95_ms','p99_ms','p999_ms','max_ms','deadline_ms','p999_slack_ms','worst_slack_ms']:
            v=[float(x[m]) for x in t];row[m]=st.median(v)
            if m in ['p99_ms','p999_ms','max_ms']:row[m+'_repeat_range']=max(v)-min(v)
        for m in ['misses','callbacks']:row[m]=sum(int(x[m]) for x in t)
        for m in ['peak_active','peak_released']:row[m]=max(int(x[m]) for x in t)
        out.append(row)
with open('C15-detune-overlap-ABBA.csv','w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=out[0]);w.writeheader();w.writerows(out)
traces=json.loads((base/'callback-event-trace-comparison.json').read_text())
# Only one synth trace per named fixture, including rate/block/ordinal
# differences. Categories are explicitly NOT disjoint: never sum them.
aggregate=co.Counter()
for row in traces:
    fields=row['file'].split('-')
    try: rate,block,taps,notes,scenario,wave=map(int,fields[2:8])
    except ValueError:continue
    if scenario not in [1,13,23] or taps!=16 or notes!=8 or wave<0:continue
    assert row['voice_counts_equal']
    for group,v in row['categories'].items():
        for kind in ['before','after']:
            for metric in ['misses','count']:
                aggregate[scenario,group,kind,metric]+=v[kind][metric]
with open('C15-event-trace-misses.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['scenario','category','baseline_misses','baseline_callbacks','candidate_misses','candidate_callbacks'])
    for sc,group in sorted({k[:2] for k in aggregate}):
        w.writerow([sc,group]+[aggregate[sc,group,k,m] for k in ['before','after'] for m in ['misses','count']])
sample=json.loads((base/'sample-event-analysis.json').read_text())['rows']
with open('C15-sample-event-evidence.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['file','scenario','sample_frame','event','loudness_match_db','pcm_null','baseline_max_step','candidate_max_step','baseline_relative_local_peak_db','candidate_relative_local_peak_db','candidate_pre_event_acceleration_db'])
    for r in sample:
        for e in r['events']:
            a,b=e['baseline'],e['after_level_matched']
            w.writerow([r['file'],r['scenario'],e['frame'],e['label'],r['rms_gain_db'],r['rms_matched_null'],a['max_step'],b['max_step'],a['max_second_difference_db_relative_local_peak'],b['max_second_difference_db_relative_local_peak'],b['event_to_prior_acceleration_db']])
print('ABBA matched summaries',len(out),'sample fixture rows',len(sample),'event windows',sum(len(r['events']) for r in sample))
