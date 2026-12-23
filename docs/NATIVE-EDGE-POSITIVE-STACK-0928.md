# Native edge bounded positive stack — 23 December 2026 (QA only; NOT a release)

Parent 334fba689e3e3933cdaacc8a7c9ca345217654d6, [actual paired run 51303832609](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51303832609). Windows 2022 x64 job 158485400600; macOS 26.7.3 ARM64 job 158485401112. Both compiled and completed real processor, native core Fourier, factory audit and full CTest. Both workflows failed CTest. Downloaded BOTH archives, verified SHA256 and unpacked:
- Windows artifact 17653176478, 90,149,664 bytes, SHA256 9e887f9dd1052d0aceb7f570c6885236b072060b01dc6a9c0787250fe4fa3d02.
- Mac artifact 17654350556, 91,043,570 bytes, SHA256 bffc10ee1f0af1b29e209d47c3d3310d20e91c78c57340252fded60b80938491.

## Actual complete paired results

Same binary, mirrored 4x/basic1x/HQ1x/HQ1x/basic1x/4x, 21 identical cases twice each, 51,694 callbacks/mode, no tracked new/delete operations. Max overlap 24 active, 16 releasing and 2 × 16 unison, not a reduction in requested work. Measurements are equal-case mean, not average of all differently sized callback sets.

| Host | Mode | Mean ms | Wall deadline misses | Zero-miss cases | p99.9 <= 50% deadline cases | Maximum wall ms |
|---|---|---:|---:|---:|---:|---:|
| Windows x64 AMD | 4x | 1.793655 | 20178 | 9/21 | 2/21 | 6.972 |
| Windows x64 AMD | basic 1x | .545041 | 0 | 21/21 | 18/21 | 1.7053 |
| Windows x64 AMD | HQ 1x | .628096 | 0 | 21/21 | 13/21 | 2.4416 |
| macOS arm64 | 4x | 2.096095 | 18397 | 2/21 | 0/21 | 251.499 |
| macOS arm64 | basic 1x | .772746 | 886 | 6/21 | 2/21 | 33.5601 |
| macOS arm64 | HQ 1x | .875016 | 1524 | 9/21 | 2/21 | 10.2188 |

Windows HQ mean 65.0% below 4x, zero misses in this controlled run; 13/21 headroom only, not universal stability. Mac HQ mean 58.3% below 4x, 1,499 of 1,524 actual wall misses had corresponding measured CPU at/above deadline, 25 below. Use exact per-outlier deadline classification; per-thread summary also counts CPU duration >= deadline on wall-passing callbacks due to timing-clock differences and rounding. 1x basic Mac 615 CPU/271 wall-only misses; 4x Mac 18,138/259. Windows raw per-thread cycles collected, not converted to milliseconds (frequency/architecture variation). No excuses for real DSP cost.

Mac HQ high clean saw scenario37 357 misses, raw pulse scenario38 1018 misses, mean 1.853/2.496 ms at 48k/128. CPU attribution per outlier overwhelmingly compute, not only scheduler. Full overlap 24 notes, no voice reductions. Mixed wave37 scenario23 25 HQ misses (basic had 426 misses) while both modes execute same mixed renderer: scheduler/host variability still substantial, independent table cost remains. Windows zero HQ misses, previous 31 now zero but different runner timing, no claim of causal improvement without controlled exact same host. All p50/p95/p99/p99.9/max, slack, repeat, per-thread CPU or cycles and actual note counts in native-edge-run-51303832609-callbacks.csv (252 records, trace/row key checked). Actual audio metrics native-edge-run-51303832609-audio.csv (500 factor/file records). High saw/pulse overlap HQ RMS +.03903/+.03039dB, mono energy delta below .00005dB, stereo correlation delta below .000021, 120–500Hz relative energy -.02683/-.02171dB, no review flag in those two cases. Max sample step delta +.000371/+.010474; not a subjective click judgment. Both platforms report identical tonal numbers within numerical floor. 21 Windows, 23 Mac HQ body flags in diagnostic low spectral bands; full CSV includes them, not a blanket quality pass. Sample-loop fixture comparisons included; actual listening and DAW play not performed.

Both platforms all 504 isolated FFT checks passed; 119/119 original factory states automated audits passed. Windows CTest 107/108; Mac CTest 109/110; only AnalogueExpansion failed on both. SoundCharacter passed. No packaging gate reached.

## Exact early vs settled relative gate

Actual complete processor coherent 1757.8125Hz fixture, not isolated kernel. Early start 85.33ms, settled start 512ms, 4096 samples each:
| Platform | Early raw/clean nonharmonic fraction | Settled raw/clean nonharmonic fraction |
|---|---|---|
| Windows | 5.95792e-10 / 4.50313e-10 | 1.46128e-10 / 3.45219e-13 |
| Mac | 5.95659e-10 / 4.50307e-10 | 1.46117e-10 / 3.41169e-13 |

Original 4x early .00279232 -> .000178922; settled .00279232 -> .000178921. Native early clean/raw ratio ~.756 fails required <.65; settled ratio .00236/.00233 PASSES unchanged threshold by a large margin. Fundamental 54.7876 -> 54.772 both windows; early and settled absolute and fundamental tests pass. Evidence clearly establishes time-varying early nonharmonic leakage but not which processor state generates it. No removal of early gate, no manufactured raw alias, no threshold changes. Add exact same-fixture 2048-sample repeat residual and early/late mean diagnostics (150 cycles in 4096 samples => discrete period 2048); stationary aliases repeat too, so nonperiodic residual can help identify envelope/DC/other transient. Original early and settled FFT checks remain required. Do not mistake corrected settled alias quality for overall early gate pass.

## Concrete next CPU change

Mac has the measured scalar pulse/saw cost above. Full fixed 16 positive-rate phase stack uses already conservative ratio ramp bound and positive gain/normalized phase invariants to eliminate redundant per-tap wrap/fallback/range branches. Phase increment and accumulation order unchanged. For pulse, only enter fast plateau renderer if max tap increment × exact table radius fits both plateau lengths. Between adjacent pulse edges, signed corrections both point toward opposite plateau; compute distances to bounding edges directly, skip zero support, evaluate one lookup when only one edge contributes or both if overlapping. Retain all periodic contributions in the prior exact general renderer outside proof. No phase reset, pitch approximation, tail, unison, gain, filter or spectral quality reduction. Windows AVX2 full stack unchanged; scalar fallback still available. Production 4x unchanged.

Standalone GCC x64 Release -O3 -ffp-contract=off local synthetic shared reference vs positive dispatch, same exact voices, 48 stacks ×16 taps ×2400 frames, four alternating pairs, small moving pitch, local median results (not ARM or plugin callbacks): raw pulses notes48/60/72/84 35.2/30.3/32.2/17.8% faster, clean pulses 33.7/27.3/35.4/-2.0%; clean note96 falls back and ±2% noise; saw improvements 0.9–13.1%. The same source benchmark now executes on actual native host in next CI pair before full processor measurement, not a standalone extra workflow. No promises about actual reduction. Local random 120k existing stack tests plus bounded fixed-16 comparisons when proven, 40k changing pitch/detune/duty frames, exact phase parity, accumulated mix <=1e-6. All 672 raw/clean scalar/dispatched/shared/positive FFT cases pass original absolute/relative/fundamental gates; raw worst -95.98dBc clean -117.49dBc. New positive spectrum CSVs and ABBA timings committed. No hidden approximation.

Still experimental: Mac native worst-case, early VCO gate, selective nonlinear/warp native equivalence, mixed waveform cost, subjective listening, actual DAWs, genuine installed VST3/AU validation on Windows/macOS, Intel Mac runtime and complete release packaging remain unresolved. 4x production remains unchanged; no QA executable or ZIP delivered as release. Preserve all acceptance gates.
