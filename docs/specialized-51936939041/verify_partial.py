"""Verify the two actual native passes preserved before the coverage assertion."""
import csv,hashlib,json,sys,wave
from pathlib import Path
import numpy as np
root=Path(sys.argv[1]);prior=json.loads(Path(sys.argv[2]).read_text())["parity"]
out=[]
for mode,folder in ((3327,"pass0-mode3327"),(7423,"pass1-mode7423")):
    p=root/folder;rows=list(csv.DictReader((p/"summary.csv").open()))
    assert len(rows)==6
    for r in rows:
        ci=int(r["case"]);stem=f"pad-{ci}"
        data=(p/(stem+"-host.f32")).read_bytes()
        sha=hashlib.sha256(data).hexdigest()
        assert sha==(p/(stem+"-float-sha.txt")).read_text().strip()
        with wave.open(str(p/(stem+".wav")),"rb") as w:
            fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
            assert len(data)==fmt[1]*fmt[3]*4
            pcm=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
        inp=(p/(stem+"-input.txt")).read_text()
        phase=(p/(stem+"-phase-control-hash.txt")).read_text().strip()
        old=next(x for x in prior if x["case"]==ci and x["mode"]==3327 and not x["count"])
        assert all(old[k]==v for k,v in {"format":fmt,"pcm":pcm,"float":sha,"input":inp,"phase_control":phase}.items())
        tr=list(csv.DictReader((p/(stem+"-trace.csv")).open()))
        assert len(tr)==int(r["callbacks"]) and [int(x["index"]) for x in tr]==list(range(len(tr)))
        vals=np.array([float(x["milliseconds"]) for x in tr])
        full=np.array([float(x["milliseconds"]) for x in tr if int(x["active"])==24 and int(x["released"])==16 and int(x["midi_events"])==0])
        deadline=float(r["deadline"])
        assert len(full)==int(r["full_no_midi"]) and int(np.count_nonzero(full>deadline))==int(r["full_misses"])
        assert int(np.count_nonzero(vals>deadline))==int(r["misses"])
        assert all(int(r[k])==0 for k in ("new_calls","new_bytes","delete_calls","worker_new","worker_bytes","worker_delete"))
        assert int(r["peak_active"])==24 and int(r["peak_released"])==24
        result={**r,"verified_input_float_pcm_phase":True,"full_mean":float(np.mean(full)),"full_p50":float(np.quantile(full,.5)),"full_p95":float(np.quantile(full,.95)),"full_p99":float(np.quantile(full,.99)),"full_p999":float(np.quantile(full,.999)),"full_max":float(np.max(full)),"raw_sha256":sha,"pcm_sha256":pcm}
        out.append(result)
json.dump(out,sys.stdout,indent=2)
