# Deferred-source qualification (X/Y), actual Windows result

**Research only — do not release, do not switch production to native rate.** Production remains the existing 4x path. Exact research head `0c9747da5761fc73f3dc6a87dcee33a45d4150ac`; workflow [51847759149](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51847759149), job 160293179010, succeeded. Artifact 17873693079, 198,265,429 bytes, SHA-256 `f9aeebe4946b3330aaf5b8372765eaa492f54c9e86ad6f95e12441501d577549`, ZIP CRC check passed (312 members). Windows Server 2022, Intel64 Family 6 Model 207 Stepping 2, GenuineIntel as reported by actual run. The native MSVC compile and scoped diagnostic succeeded; ordinary CTest and 119 factory audit were intentionally not part of this diagnostic.

Independent verification reads the raw CSV traces, 24-bit PCM sample bytes, count logs, and archive, and cross-checks prior X parity and route records. 88 six-second stereo PCM renders exactly match prior X hashes (four passes per host/case/suite). 198,000 timed callbacks, 99,000 separately counted callbacks, 528 exact prior route records with multiplicity, 44 exact age-packet and 44 LFO-cohort rows, pitch/legacy/lifecycle route gates. Each Y count run explicitly selected deferred mode, submitted == flushed == sum of both actual source call counts, peak queue 48. All workloads configured full 16x2 unison, actual peak 24 active notes including 16 release tails, zero tracked new/delete. Counts/proofs apply to the declared test routes, not all engine functionality.

## Timing (pooled raw callbacks, same binary X/Y/Y/X)

Deadline 2.666667 ms, 48k/128 and 96k/256. Equal per-case callback counts; arithmetic mean across raw callbacks. Worst p99.9 below means maximum of the per-case p99.9, not pooled p99.9.

| host | group | callbacks/mode | X mean ms | Y mean ms | X misses | Y misses | worst case p99.9 X/Y ms | maximum X/Y ms |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 48k | all | 49,500 | 2.070533 | 2.058776 | 3,530 | 2,406 | see pooled CSV | see pooled CSV |
| 48k | 24 active, 16 released, no MIDI | 39,836 | 2.318902 | 2.304783 | 3,383 | 2,270 | 4.182989 / 3.921910 | 5.7824 / 6.0032 |
| 96k | all | 49,500 | 3.922763 | 3.941292 | 43,334 | 43,335 | see pooled CSV | see pooled CSV |
| 96k | 24 active, 16 released, no MIDI | 39,836 | 4.391196 | 4.409811 | 39,836 | 39,836 | 6.419048 / 6.812810 | 8.6584 / 8.5782 |

At 48k full/no MIDI held 46 mean 1.97526 -> 1.92955, misses 219 -> 47; moving 44 mean 2.122 -> 2.04687, misses 290 -> 10; negative 54 mean 2.69287 -> 2.67467, misses 2,537 -> 1,919, p99.9 3.60963 -> 3.85264. At 96k negative 54 full mean 5.13925 -> 5.12298, p99.9 6.36159 -> 5.92668. Runner variation and raw cycle counter are not proof of actual thread CPU or scheduler cause. **The timing gate fails, particularly every full-overlap callback at 96k.** Improved 48k misses cannot justify adopting Y as a speed fix. Exact X/Y PCM is not equivalence to the production 4x engine, nor evidence of perceptual parity. No DAW playback, independent factory/preset audit, plug-in install/upgrade/uninstall, physical Intel/AMD validation, or Mac result occurred in this job.

Complete compact actual report/CSV/24 per-run logs and independent verifier: `warp-deferred-51847759149/`; raw traces and PCM in verified workflow artifact.

## Follow-up local research

- `research-deferred-tile-0928/`: actual captured-source replay, exact seven-frame tile boundary; both chronological and fused temporal variants regress. No native job.
- `research-fused-source-0928/`: direct fused source preparation and frame-local geometry/shape cohorts, exact captured-source replay; regress at both rates despite high hit rate. No native job.
- `research-filter-pair-0928/`: exact synthetic two-note filter-pair kernel with existing interleaved state; isolated saving at most 34.7 us even on 384k internal rate, too small to validate a new whole-engine candidate by itself. No native job.

Next: prioritize a note input packet and broad source/filter/post-VCA dataflow with explicit state and lifecycle accounting. Do not launch another near-identical source-kernel run merely to generate activity. See `NATIVE-NOTE-STAGE-PLAN-0928.md`.
