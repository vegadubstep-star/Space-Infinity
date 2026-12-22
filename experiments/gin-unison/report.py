"""Verify paired isolated measurements; not a production release gate."""
import csv
import math
import sys
from collections import defaultdict
from pathlib import Path

source = Path(sys.argv[1])
rows = list(csv.DictReader(source.open(newline="")))
groups = defaultdict(dict)
for row in rows:
    case = tuple(int(row[k]) for k in ("host_rate", "internal_factor", "host_block", "notes", "taps", "moving_detune", "repeat"))
    engine = row["engine"]
    assert engine in {"gin_original", "infinity_table_kernel"}
    assert engine not in groups[case]
    assert int(row["callbacks"]) == 400
    for key in ("mean_ms", "p50_ms", "p95_ms", "p99_ms", "max_ms", "rms", "peak", "abs_dc", "correlation", "mono_rms_ratio"):
        assert math.isfinite(float(row[key])), (case, engine, key)
    assert 0 <= int(row["deadline_misses"]) <= 400
    assert float(row["rms"]) > 0
    groups[case][engine] = row

settings = [(44100, 1, 64), (48000, 1, 64), (48000, 1, 128), (48000, 1, 256), (48000, 2, 128), (48000, 4, 128), (96000, 1, 128)]
expected = {(*setting, notes, taps, moving, repeat)
            for setting in settings for notes in (1, 4, 8, 24)
            for taps in (1, 4, 8, 16) for moving in (0, 1) for repeat in (0, 1)
            if not moving or (setting[0] == 48000 and setting[2] == 128 and notes == 24)}
assert set(groups) == expected, (len(groups), len(expected))
assert all(len(pair)==2 for pair in groups.values())
lines = ["# Original Gin reference versus isolated Infinity table kernel", "",
         f"{len(rows)} native measurements, {len(groups)} matched pairs.",
         "Times are per oscillator-only callback, not full-VST CPU.",
         "Ratios above 1 favour Gin. No sound equivalence implied.", "",
         "## 48 kHz / 128 samples / 24 notes / 16 taps / 2 oscillators",
         "factor | detune | repeat | Infinity p99 ms | Gin p99 ms | p99 speedup | deadline misses (Infinity / Gin)",
         "---|---|---|---|---|---|---"]
for case, p in sorted(groups.items()):
    rate, factor, block, notes, taps, moving, repeat = case
    if (rate, block, notes, taps) != (48000,128,24,16):
        continue
    a,b = p["infinity_table_kernel"],p["gin_original"]
    am,bm = float(a["p99_ms"]),float(b["p99_ms"])
    lines.append(f"{factor} | {'moving' if moving else 'fixed'} | {repeat} | {am:.3f} | {bm:.3f} | {am/max(bm,1e-12):.2f} | {a['deadline_misses']} / {b['deadline_misses']}")
summary = "\n".join(lines)+"\n"
source.with_name("summary.md").write_text(summary)
print(summary)
