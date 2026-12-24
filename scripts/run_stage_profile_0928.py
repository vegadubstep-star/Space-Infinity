"""Separate, non-release stage profiler on unchanged candidate DSP."""
import csv, json, os, platform, subprocess, sys
from pathlib import Path
import numpy as np
legacy="--legacy" in sys.argv
legacy_baseline="--baseline" in sys.argv
out=Path("release/native-edge-quality/legacy-stage-profile" if legacy else "release/native-edge-quality/stage-profile");out.mkdir(parents=True,exist_ok=True)
exe=[p.resolve() for p in Path("native-vst3/build/SpaceInfinitySmoke_artefacts").rglob("*") if p.is_file() and p.name in ("SpaceInfinitySmoke","SpaceInfinitySmoke.exe","Space Infinity Smoke","Space Infinity Smoke.exe")]
assert len(exe)==1,exe
summary=[]
for i,mode in enumerate((1,3,3,1) if legacy else (0,1,2,3,3,2,1,0)):
 folder=out/f"pass{i}-mode{mode}";folder.mkdir()
 env=os.environ.copy();env.update(INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_RATE_NO_AUDIO="1",INFINITY_STAGE_PROFILE=str(mode),INFINITY_COMPACT_MIP="1",INFINITY_COMPACT_SUITE="1",INFINITY_TRIANGLE_SUITE="1",INFINITY_TRIANGLE_MOTION_SUITE="1",INFINITY_COMPACT_MIXED_SUITE="1")
 for name in ("INFINITY_EDGE_PREVIOUS","INFINITY_EDGE_LOOKUP_PREVIOUS","INFINITY_COMPACT_VECTOR_PREVIOUS","INFINITY_COMPACT_WIDE_PREVIOUS","INFINITY_COMPACT_MIXED_PREVIOUS","INFINITY_RAW_TRIANGLE_PREVIOUS","INFINITY_TRIANGLE_VECTOR_PREVIOUS"):
  env.pop(name,None)
 if legacy:
  env.update(INFINITY_NOTE_DEPENDENCY_SUITE="1",INFINITY_ATTACK_DEPENDENCY_SUITE="1",INFINITY_LEGACY_LOD_SUITE="1")
  env.pop("INFINITY_EDGE_HQ",None)
  env.pop("INFINITY_COUNT_GUARDED_LEGACY_LOD",None)
  if not legacy_baseline:env["INFINITY_GUARDED_LEGACY_LOD"]="1"
  else:env.pop("INFINITY_GUARDED_LEGACY_LOD",None)
 subprocess.run([str(exe[0]),"--rate-architecture-0928",str(folder),"4" if legacy else "1"],env=env,check=True)
 with (folder/"callbacks.csv").open() as f: rows=list(csv.DictReader(f))
 assert len(rows)==(33 if legacy else 29)
 count=sum(int(r["callbacks"]) for r in rows)
 assert count==(44037 if legacy else 35037),count
 if summary:assert count==summary[0]["callbacks"],count
 assert all(int(r["new_calls"])+int(r["new_bytes"])+int(r["delete_calls"])==0 for r in rows)
 for r in rows:
  if int(r["scenario"]) in ((23,37,38,39,40,41,42,43,44,45) if legacy else (23,37,38,39,40,41)):assert int(r["peak_active"])==24 and int(r["peak_released"])==16
 stats=[]
 if mode:
  for f in sorted(folder.glob("stage-*.csv")):
   with f.open() as stream: records=list(csv.DictReader(stream))
   assert records and all(int(r["host_total_calls"])==1 for r in records)
   keys=[k for k in records[0] if k.endswith("_ns")]
   route_keys=[k for k in records[0] if k.endswith("_route_calls")]
   # Group identical end-of-buffer note/tail counts and MIDI event state.
   groups={}
   for r in records:
    group=(r["active"],r["released"],r["midi_events"])
    groups.setdefault(group,[]).append(r)
   for group,rs in groups.items():
    if len(rs)<3:continue
    med={k:float(np.median([int(r[k]) for r in rs])) for k in keys}
    worst=max(rs,key=lambda r:float(r["wall_ms"]))
    misses=sum(float(r["wall_ms"])>float(r["deadline_ms"]) for r in rs)
    stats.append(dict(case=f.name,active=int(group[0]),released=int(group[1]),midi_events=int(group[2]),n=len(rs),profiled_misses=misses,
      median_stage_ns=med,route_calls={k:sum(int(r[k]) for r in rs) for k in route_keys},worst_callback=worst))
  assert len(list(folder.glob("stage-*.csv")))==(33 if legacy else 29)
 summary.append(dict(mode=mode,pass_number=i,callbacks=count,cases=rows,stage_groups=stats))
 print(f"Profile pass {i}, mode {mode}: {count} callbacks, {sum(int(r['misses']) for r in rows)} profiled/diagnostic wall misses",flush=True)
(out/"stage-report.json").write_text(json.dumps(dict(machine=platform.platform(),processor=platform.processor(),rate_factor=4 if legacy else 1,guarded_lod=legacy and not legacy_baseline,passes=summary,
 limitations=["Stage timers perturb timing, especially mode 2; never use these as release acceptance results.",
 "Mode 1 records full host, setup, sample loop and after-loop times. Host total includes render phases; residual includes host I/O, rack and meter.",
 "Mode 2 rotates one sampled frame per 16; note stage ns sum across sampled note visits, not whole callback. VoiceLoop includes note clocks, Source includes nested Stack. Samples not measured cannot be assigned a cause from these clocks.",
 "Mode 3 partitions note setup and source into finer exclusive cursor intervals: note_setup (entry/LFO), note_controls, filter_envelope, cutoff, voice_mix, amp_envelope; source (sample path), source_pitch, source_scan_sub, source_modulator, source_stacks_routing (includes nested Stack through mixer). Modes 2/3 are not directly comparable in absolute overhead.",
 "Mode 3 counts outer compact stack dispatch: uniform proven tier, heterogeneous proof fallback, four, scalar, or other. Heterogeneous means no whole-stack tier proof and does not imply every internal group crossed tiers. Counts only sampled frames.",
 "Legacy route counters record named dispatch calls only, not exhaustive stack attribution; zero for non-4x. Mode 1/3 timings are diagnostic and not release gate.",
 "Thread cycles are raw; no conversion to CPU time or attribution of wall misses to scheduler without evidence. No listening or release qualification."]),indent=2))

