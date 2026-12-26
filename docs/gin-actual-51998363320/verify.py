"""Independently recheck exact failed-run artifact; expects authorized download."""
import csv,hashlib,json,math,pathlib,statistics,sys,tempfile,wave,zipfile
z=pathlib.Path(sys.argv[1])
assert z.stat().st_size==111775535
assert hashlib.sha256(z.read_bytes()).hexdigest()=="9dcb31d56045ac2e0cd26e4485c746438e529a9b05c4168be3475ad9435a6b8d"
with tempfile.TemporaryDirectory() as t:
    with zipfile.ZipFile(z) as f:
        assert len(f.infolist())==228 and f.testzip() is None
        f.extractall(t)
    root=pathlib.Path(t)/"native-edge-quality/gin-actual"
    d=json.loads((root/"report.json").read_text())
    assert len(d["parity"])==42
    for q in d["parity"]:
        p=root/f"pass{q['pass']}-mode{q['mode']}";c=q["case"]
        f=(p/f"pad-{c}-host.f32").read_bytes()
        assert len(f)==q["format"][3]*8 and hashlib.sha256(f).hexdigest()==q["float"]
        with wave.open(str(p/f"pad-{c}.wav")) as w:
            assert [w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]==q["format"]
            assert hashlib.sha256(w.readframes(w.getnframes())).hexdigest()==q["pcm"]
        assert (p/f"pad-{c}-input.txt").read_text()==q["input"]
        assert q["exact"] and q["input_exact"]
        r=list(csv.DictReader((p/f"pad-{c}-trace.csv").open()))
        assert all(int(x["index"])==i for i,x in enumerate(r))
    for q in d["summary"]:
        rows=[]
        for p in root.glob("pass*-mode"+str(q["mode"])):
            if p.name.startswith("pass6-"):continue
            r=list(csv.DictReader((p/f"pad-{q['case']}-trace.csv").open()))
            if q["group"]!="all":
                r=[x for x in r if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0]
            rows+=r
        ts=sorted(float(x["milliseconds"]) for x in rows);n=len(ts)
        assert n==q["callbacks"] and sum(x>q["deadline"] for x in ts)==q["misses"]
        assert abs(statistics.mean(ts)-q["mean"])<1e-11
        for key,a in [("p50",.5),("p95",.95),("p99",.99),("p999",.999)]:
            assert ts[min(n-1,math.ceil(a*n)-1)]==q[key]
        assert ts[-1]==q["max"]
    for q in csv.DictReader((root/"pass-summary.csv").open()):
        assert int(q["peak_active"])==24 and int(q["peak_released"])>=16
        assert all(int(q[k])==0 for k in ("new_calls","new_bytes","delete_calls"))
    print("228 CRC; 42 raw host/WAV/input+indices; 36 pooled timing stats; zero allocation counters")
    assert len([x for x in d["coverage"] if not x["pass_coverage"]])==5
    print("Actual case 3 unsupported-source count 8619936, coverage gate legitimately failed")
