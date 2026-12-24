# Full-rate stage findings and controlled intermediate-rate research — 0.9.28

## Verified prior artifacts

Run 51589478941 / job 159451005501, commit 2199cd47a9c174db971cc164349aade8aac014f8; artifact 17770852902, 8,849,418 bytes, SHA-256 `e0f4d4f347adc44d08aa8ab721011c3e07da249cc4cdfcef1b02b95de993a4a1`. Download and ZIP CRC passed. Windows Server 2022 AMD64 Family 25 Model 17 Stepping 1. Native compile and stage profile succeeded. This was intentionally an instrumented, unchanged-DSP research run; native regression/factory steps were skipped, not assumed passed in this job. The preceding full 4x guarded LOD run 51579914282 (108/108 CTests, 119/119 exact factory dry/wet states, 146 stress/tone and 168 stationary warp/nonlinear PCM pairs exact) remains documented in LEGACY-STAGE-0928.md.

Four passes of 44,037 callbacks each, modes 1/3/3/1, actual misses 27,050/28,587/28,326/26,928. Clocks alter timing; these are not uninstrumented acceptance data. Each dense full-overlap case had 2,111 no-MIDI callbacks at 24 active notes, including 16 releasing, all missed. Both oscillators retain all requested 16 taps. Mode 1 records full host and render-loop times, not thread CPU.

| case | first median host/loop ms | second median host/loop ms |
|---|---:|---:|
| 23 saw | 4.1098/3.7933 | 4.0707/3.7625 |
| 23 shape 37 | 5.8564/5.5710 | 5.8420/5.5443 |
| 37 high clean saw | 4.1959/3.8882 | 4.1948/3.8786 |
| 38 raw pulse | 4.4391/4.1558 | 4.4137/4.1218 |
| 39 raw triangle | 5.3637/5.0769 | 5.3789/5.0805 |
| 40 moving triangle | 6.1265/5.8338 | 6.1741/5.8644 |
| 41 dual local scans/detune | 9.0555/8.7355 | 9.1299/8.8056 |
| 42 plus attack | 8.9826/8.6661 | 9.0474/8.7227 |
| 43 plus cutoff | 9.6166/9.2919 | 9.6414/9.3137 |
| 44 mirror/PWM | 10.4062/10.0754 | 10.4643/10.1321 |
| 45 FM/sub-FM | 11.1502/10.8137 | 11.1255/10.7827 |

Deadline 2.66667 ms for these cases. Case 2 48k/512 16 notes, 8 taps: host 16.271/16.191 ms vs 10.66667 deadline; loop 15.0745/14.966. Case 0 96k/256 16 notes 16 taps: host 5.7579/5.6662 vs 2.66667 deadline; loop 5.1648/5.0891.

Mode 3 measures 1 of every 16 **internal** frames with rotating cursor. Full-overlap median aggregate sampled voice loop and nested oscillator-stack time (microseconds) case 41 831.7/833.4 and 325.3/324.7. Note setup 28.7/28.8, controls 26.1/26.0, filter envelope 33.0/32.9, cutoff 25.2/25.1, mix 28.3/28.1, amp 35.1/35.2, pitch 26.5/26.3, scan 24.1/24.0, modulator 31.2/33.0, filter 26.2/26.3, VCA 44.9/44.6. Stack/routing 426.4/426.2 includes nested stack. Cutoff case43 71.7/71.5 vs case41 25.2/25.1. The 3,242,496 sampled outer calls per pass in each of cases 41–43 use the dynamic vector route. Case44 mirror/PWM each 1,621,248, nested stack 399.3/398.6; case45 FM/sub-FM each 1,621,248, stack 384.8/384.2, modulator 69/71.1. Case23 saw uses sparse route 3,242,496, stack 74.0/73.9 vs shape37 adjacent route same count, stack 182.0/182.2. High saw37 sparse 3,107,392 and saw16 135,104; raw pulse38 positive16 all 3,242,496. Triangles 39/40 unclassified; counters not exhaustive. Case2 512/16-note table contiguous 96,256, stack 533.8/530.6, routing 807.3/803.1. 96k256 saw sparse190,464, stack95.3/93.8. All sampled numbers include clock overhead, are nested/nonadditive and cannot be extrapolated directly as exact full callback stage times. The compressed exact stage report and CSVs retain all 132 timing rows, 288 stage groups, and worst callback records.

These results corroborate that full 4x costs on several dense cases are multiple times the callback budget. No small oscillator kernel alone is likely to close that gap: substantial control, source and note/filter work remains. Existing guarded LOD optimization is exact PCM but only 4.84% lower mean, 52,722 misses vs 55,159 original; the same 46,782 full-overlap no-MIDI misses in both. No scheduler explanation. The native 1x alternative was much faster but actual stationary warped/nonlinear measurements expose major nonharmonic-energy and upper-band differences (e.g. A5 clean saw FM -36.09 dB vs -82.38 dB actual 96k-host4x; 48k4x -72.62). Native 1x is not a validated production substitute.

## Next controlled measurement (no DSP changes)

Existing `useRateArchitectureForTesting(2)` / economy oversampler already exists: one half-band stage, internal sample rate ×2; actual processor uses existing legacy oscillators, note/filter/mixer stages and decimator. The existing Smoke CLI accepts 1/2/4 and asserts actual rate. No processor, default rate, presets, parameters, or production processing altered. This experiment is not adoption of 2x, and 4x remains production. Both comparisons explicitly disable guarded LOD and native edge options to isolate the change in internal rate on original legacy processing. The guarded 4x results above are separate.

Same binary 4x/2x/2x/4x mirrored, full 33 previously measured workloads (the test-only scenario guard includes moving 44/45 for 2x as well), 44,037 callbacks/pass, original host rates and buffers, both oscillator stacks full, immutable factory inputs; assert zero tracked allocations/deletes, 24 active/16 released on overlap, equal callbacks, 146 corresponding 24-bit stress/tone WAV files with identical format and frame count. Keep all uninstrumented per-callback wall/raw thread cycle/MIDI/active/release traces, p50/p95/p99/p99.9/max and deadline slack/misses. Compare same-runtime audio level, stereo/mono, crest, spectral bands and max step; variations flagged, not perceptually accepted. Separate stationary 84-probe set at each of 48/96 kHz host per rate (336 total): plain, FM, mirror, PWM, sub-FM and two nonlinear filter configurations, isolated raw/clean saw/shape37 A3/A4/A5. Record absolute and relative harmonic/nominal sideband, nonharmonic, frequency/spatial and level metrics within common 20 kHz band. 96k-host4x is a comparative reference not ideal; detune/motion/full unison in stress fixtures, stationary probe not an adequate moving quality test, coincident folds inseparable, no audible equivalence claim. No DAW/subjective proof or release installer.

Only this explicit research tag skips unchanged full native gate rerun; ordinary full QA remains mandatory for actual DSP changes and final release. Prior full native and 4x audited inputs remain unmodified. If 2x also has serious slow/quality limitations, do not silently adopt; use measured rate-dependent/control/stage cost to guide a transparently validated selective high-rate or analytic architecture. All prior gates still required before release.

Local verification: exact parent workflow and test header blobs checked (header modification only the rate condition); Python syntax verified and both audio analysis functions read all 146 stress/tone and all 168 stationary prior verified 4x WAV inputs successfully. No 2x processor execution locally or native MSVC results yet.
