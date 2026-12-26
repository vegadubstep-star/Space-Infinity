"""Verify raw evidence against report and previously archived PCM fingerprints."""
import csv,hashlib,json,sys,wave,zipfile
from collections import defaultdict
from pathlib import Path
root=Path(sys.argv[1])
prior=json.loads(Path(sys.argv[2]).read_text())
report=json.loads((root/'report.json').read_text())
with zipfile.ZipFile(sys.argv[3]) as z:
    assert z.testzip() is None
    print('CRC members',len(z.namelist()))
print('ZIP SHA256',hashlib.sha256(Path(sys.argv[3]).read_bytes()).hexdigest())
ref={r['case']:r for r in prior['parity'] if r['mode']==3}
groups=defaultdict(list)
counts=defaultdict(int)
for r in report['parity']:
    p=root/f"pass{r['pass']}-mode{r['mode']}"
    k=r['case']
    s=next(row for row in csv.DictReader((p/'summary.csv').open()) if int(row['case'])==k)
    with wave.open(str(p/f'pad-{k}.wav'),'rb') as w:
        assert [w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]==r['format']
        assert hashlib.sha256(w.readframes(w.getnframes())).hexdigest()==r['pcm']==ref[k]['pcm']
    assert (p/f'pad-{k}-float-sha.txt').read_text().strip()==r['float']==ref[k]['float']
    assert (p/f'pad-{k}-input.txt').read_text()==r['input']==ref[k]['input']
    assert all(int(s[x])==0 for x in ('new_calls','new_bytes','delete_calls'))
    assert int(s['peak_active'])==int(s['peak_released'])==24
    rows=list(csv.DictReader((p/f'pad-{k}-trace.csv').open()))
    assert [int(x['index']) for x in rows]==list(range(len(rows)))
    assert len(rows)==int(s['callbacks'])
    full=[x for x in rows if int(x['midi_events'])==0 and int(x['active'])==24 and int(x['released'])==16]
    def misses(rr):return sum(float(x['milliseconds'])>float(x['deadline_ms']) for x in rr)
    assert len(full)==int(s['full_no_midi']) and misses(full)==int(s['full_misses'])
    assert misses(rows)==int(s['misses'])
    if not r['count']:
        for name,rr in [('all',rows),('full24-16-nomidi',full)]:
            groups[k,r['mode'],name]+=rr
    else:
        for c in report['coverage']:counts[c]+=int(s[c])
assert dict(counts)==report['coverage']
for row in report['summary']:
    rr=groups[row['case'],row['mode'],row['group']]
    xs=sorted(float(x['milliseconds']) for x in rr)
    assert len(xs)==row['callbacks'] and misses(rr)==row['misses']
    assert abs(sum(xs)/len(xs)-row['mean'])<1e-10
    assert xs[-1]==row['max']
    for k,q in [('p50',.5),('p95',.95),('p99',.99),('p999',.999)]:
        # CI uses rounded percentile rank, not interpolation.
        assert row[k] in xs
print('Verified',len(report['parity']),'raw PCM/float hash files/input records, prior parity, allocation/trace/count coverage',dict(counts))
for mode in (3,7):
    for name in ('all','full24-16-nomidi'):
        rr=[x for (case,m,n),gg in groups.items() if m==mode and n==name for x in gg]
        print(mode,name,len(rr),misses(rr))
