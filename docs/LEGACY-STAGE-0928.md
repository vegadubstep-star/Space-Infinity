# Space Infinity 0.9.28 — actual full 4x paired results and stage follow-up

## Verified result
[Run 51579914282](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51579914282), job 159419135390, commit 7fbb49ef2c93b5ff48f97f9191432c02bdbec9ef, artifact 17768817214, 105629767 bytes, SHA-256 5875f4c3cabfbee33c56079b870e7d5a7b74c4abcfcb9a5561850dd0bbaac7fe. Artifact downloaded and ZIP integrity checked. Windows Server 2022, AMD64 family 25 model 17 stepping 1. Actual logs and archived data agree: 108/108 native CTests including 1M guarded stacks and 1M midpoint adjacent LOD tests, 119/119 exact factory-input dry/wet audits, 0 review. 146/146 stress and isolated tone plus 168/168 stationary warp/nonlinear PCM exact (24-bit, same format/digest). Retained full rate 4x, 16×2 taps, 24 notes including 16 releases; all 33 cases per pass, 44037 callbacks per pass, 88074 per mode; zero tracked allocation/deletion. No quality cut. 
ABBA same binary; per-pass equal-case means 4.268204 / 4.054667 / 4.050826 / 4.249889 ms; misses 27585 / 26353 / 26369 / 27574.

| Measure | Baseline 4x | Guarded 4x |
|---|---:|---:|
| Mean of case means (ms) | 4.259047 | 4.052747 |
| Deadline misses | 55159 | 52722 |
| Zero miss cases /33 | 9 | 8 |
| p99.9 half-deadline cases /33 | 3 | 3 |
| Max (ms) | 17.8733 | 17.2630 |
| No-MIDI full 24/16 misses | 46782 | 46782 |

Mean reduction 4.84% overall, 2437 fewer deadline misses, but dense overlaps have NOT been solved. Both baseline and guarded missed all 4500 callbacks in each of cases 41–45 (2.666667 ms deadline). 
| case | mean baseline -> guarded ms | worst repeat p99.9 baseline -> guarded ms | misses baseline -> guarded |
|---|---:|---:|---:|
| 3 FM | 2.7278 -> 2.4927 | 3.0671 -> 2.7982 | 2250 -> 14 |
| 4 mirror | 2.6246 -> 2.3919 | 3.2834 -> 2.7838 | 184 -> 4 |
| 28 PWM/subFM | 3.6408 -> 3.1940 | 4.1240 -> 3.5379 | 2250 -> 2250 |
| 41 dynamic dual scans/local detune | 9.7073 -> 8.6152 | 11.3130 -> 11.4820 | 4500 -> 4500 |
| 42 + local attack | 9.5487 -> 8.4756 | 11.5275 -> 11.1784 | 4500 -> 4500 |
| 43 + local cutoff | 10.1679 -> 9.0836 | 12.6585 -> 10.6167 | 4500 -> 4500 |
| 44 dual moving mirror/PWM | 11.1590 -> 9.8711 | 14.3043 -> 10.9392 | 4500 -> 4500 |
| 45 dual moving FM/subFM | 11.8002 -> 10.4782 | 16.4219 -> 13.8479 | 4500 -> 4500 |

Actual separate route-count pass shows 54,156,528 full-vector dynamic stack calls each case 41–43; 27,078,656 each mirror and PWM case44 and each FM/subFM case45. These are stack calls, not tap counts; 16 positive lanes per stack. 132 callback summary rows with p50/p95/p99/p99.9/max/deadline, 66 paired summary rows, 303 matched miss groups (same pass/case/note/release/MIDI counts), 314 PCM comparisons, route counts and native audit/test logs archived. Raw traces and PCM remain in verified artifact, not a release. Matched groups do not prove scheduler cause. The severe missed deadlines, unchanged 24/16 no-MIDI misses and prior native-rate warp/nonlinear spectral gaps prohibit packaging.

## Next separate measured step
Profile the exact quality-preserving guarded 4x on the real processor (no source DSP change) because evidence identifies a persistent several-fold budget overrun, including both moving warped and ordinary dense overlap. Dedicated [qa-legacy-stage] mode, all 33 cases with full original durations, four 44037-callback passes (modes 1/3/3/1): full host/render setup/loop/after timing, rotating one of 16 internal frames for detailed note controls, filter envelope/cutoff, mix, amp envelope, source pitch/scan/sub/modulator and nested stacks. Count selected 4x dispatch paths (sparse, positive saw/pulse, contiguous, cached adjacent table, vector dynamic, each vector warp, dynamic/warp scalar). Named counts are sampled and not exhaustive. Instrumentation perturbs timing, not a release gate: use only to locate cost. Ordinary uninstrumented workflows and gates unchanged, no duplicate full regressions of unchanged audio code. Local Python syntax and actual latest-source injection anchors pass; native compile pending. New table LOD isolated variant rejected after small mixed local gains; no speculative production change. No installer or subjective/DAW claims.
