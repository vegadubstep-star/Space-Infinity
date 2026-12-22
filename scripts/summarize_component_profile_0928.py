"""Summarize diagnostic-only sampled stage timings; not deadline measurements."""
from pathlib import Path
import csv,json,sys
direct_stages = {"global_sample_pre","global_sample_post","voice_dispatch","voice_modulation",
                 "filter_control","envelope_pitch","sample_read","synth_preparation","oscillator_A",
                 "oscillator_B","mixer_noise","filter_dsp","vca_colour"}
reports=[]
for path in sorted(Path(sys.argv[1]).glob("profile-*.csv")):
    # names are nonnegative except sample waveform -1/-2
    raw=path.stem.split("-",6)
    if len(raw)!=7: raise ValueError(path)
    rate,block,taps,notes,scenario,wave=map(int,raw[1:])
    with path.open() as f: rows=list(csv.DictReader(f))
    assert rows and all(int(r["internal_samples"])>0 and int(r["selected_internal_samples"])>0 for r in rows)
    names={r["stage"]:r for r in rows}
    assert len(names)==len(rows) and direct_stages <= set(names)
    stage_ns={s:int(names[s]["raw_ns"]) for s in direct_stages}
    total=sum(stage_ns.values())
    assert total>0
    rank=sorted(direct_stages,key=lambda s:stage_ns[s],reverse=True)
    reports.append({"file":path.name,"rate":rate,"block":block,"taps":taps,"notes":notes,
        "scenario":scenario,"wave":wave,"internal_samples":int(rows[0]["internal_samples"]),
        "sampled_internal_samples":int(rows[0]["selected_internal_samples"]),
        "callback_raw_ns":int(names["callback_total"]["raw_ns"]),
        "render_raw_ns":int(names["render_total"]["raw_ns"]),
        "stages":[{"stage":s,"raw_ns":stage_ns[s],"calls":int(names[s]["calls"]),
                   "sampled_share_percent":100*stage_ns[s]/total} for s in rank]})
if not reports: raise ValueError("No sampled profiles")
report={"note":"Sampled every 127 internal samples with per-stage clock reads; timing overhead, scheduling and sample selection can bias short stages. Shares are among these non-overlapping stage regions only. They are not production callback deadlines. Entire callback and render times overlap stage measurements and are reported separately.", "profiles":reports}
(Path(sys.argv[1])/"profile-summary.json").write_text(json.dumps(report,indent=2))
for r in reports:
    print(r["file"],", ".join(f'{s["stage"]} {s["sampled_share_percent"]:.1f}%' for s in r["stages"][:4]))
