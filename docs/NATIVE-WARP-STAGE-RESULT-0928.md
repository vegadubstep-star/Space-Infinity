# Actual native clean-warp F stage profile (2026-12-25)
Diagnostic, not release qualification. Exact commit `a54ac136d548c250b84b31284f72cbc734213456`, Windows Server 2022 AMD64 Family25 Model1 Stepping1. Run [51689368457](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51689368457), job159783740062 succeeded. Artifact17810988663 separately downloaded, 33,112,225 bytes, SHA-256 `da5e5cd91b9cbd9aa27ad544034925d7d68e6cffc9bae54cc344dbb07310925c`, ZIP CRC verified. No release package.
 
Same verified F narrow clean saw mirror/PWM experiment, no DSP change. Six mirrored passes 1/3/4/4/3/1 at each 48k128 and 96k256, five actual held/moving overlap cases44/46/47/48/49, 2250 callbacks/case = 135,000 callbacks. Separate full regression/factory not repeated on this instrumented unchanged experiment. Actual peak/final24 active including16 released,16x2 taps, zero tracked allocation/deallocation all 60 records. All 60 PCM hashes exact for corresponding rate/case, 10 retained actual WAVs separately hashed. All 10 also exact to previous verified F run51673656549 (different runner), not a cross-rate or production 4x null. Independent raw trace recomputation in `warp-stage-51689368457/collect.py`: complete callback indices, wall/cycle trace agreement, host chunks (1 or block/64), exact rendered frames, sampled frame counts, per-route full16 counts and raw callback misses. 60 independent timing and 240 stage group rows archived; raw traces in verified artifact.

Actual total misses by pass at 48k: 10804/10795/10818/10797/10793/10790; 96k: 11088/11116/11154/11168/11133/11104. All 21,110 full24/16 no-MIDI callbacks per rate/mode missed, 2.666667 ms deadline. These clocks perturb performance, particularly mode4 nested stack detail. Cross-run differences in CPU hardware and clocks prohibit claims about a processing regression or scheduler. Raw thread cycles are not thread CPU time. 

Mode1 mean of two full/no-MIDI group medians, host/inside-loop ms:
| case | 48k host / loop | 96k host / loop |
|---|---:|---:|
| 44 moving | 3.3204 / 3.0717 | 6.4671 / 5.9814 |
| 46 held | 3.1761 / 2.9376 | 6.2490 / 5.7764 |
| 47 local mix | 3.3504 / 3.1028 | 6.5462 / 6.0599 |
| 48 local mix/res/width/noise | 3.5747 / 3.3279 | 7.0465 / 6.5609 |
| 49 sustain fallback | 3.6469 / 3.4051 | 7.2398 / 6.7583 |

Mode3 1/16 internal-frame sampling (full/no-MIDI case44), mean of two group medians in microseconds:
| stage | 48k | 96k |
|---|---:|---:|
| voice loop | 269.2 | 544.0 |
| stack/routing | 153.2 | 308.8 |
| nested source stack | 121.1 | 244.2 |
| note setup | 9.1 | 18.3 |
| note controls | 7.0 | 14.1 |
| filter envelope | 8.4 | 17.1 |
| cutoff | 6.7 | 13.3 |
| mix | 7.3 | 14.6 |
| amp envelope | 9.8 | 19.9 |
| source pitch | 7.6 | 15.2 |
| scan/sub | 7.3 | 14.7 |
| modulator | 9.4 | 18.8 |
| filter | 7.8 | 15.5 |
| VCA | 13.1 | 26.6 |

Mode4 separate nested warp detail adds clocks per 4-lane group. Case44 48k prepare/phase/lookup/mix 14.4/52.2/107.5/59us; 96k 28.8/104/214.9/117.5us. Nested stack rises from 121 to ~267us and 244 to ~538us when the extra clocks are enabled. Nested nonadditive medians cannot be interpreted as exact isolated or uninstrumented CPU percentages. Route counts are selected, not exhaustive. Actual disjoint-support 48k two mode4 full/no-MIDI passes each moving case 5,926,562 disjoint vs 558,430 overlap groups (91.389% disjoint); held46 5,877,024/607,968 (90.625%). At 96k every case each two passes 12,969,984 disjoint/0 overlap. This confirms the stack remains a material source of work but the other note controls/filter/mix also consume a substantial part of processing. One tiny lookup optimization cannot close the full-rate or 96k deficit. Do not switch production to native or intermediate rate: known FM, nonlinearity, wider warp and scan quality gaps remain.

Artifacts for this narrow research are not installers; no real DAW multi-instance or subjective listening proof. Original 4x engine and factory inputs remain unchanged. Local analytic aggregate event deposition is a separate hypothesis with explicit latency and model limitations, not proof of a release-equivalent route.
