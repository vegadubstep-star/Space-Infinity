# 0.9.28 native diagnostic: measured raw triangle sound fix, vectorize full slope stacks

## Actual preceding Windows run

[Run 51495868222](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51495868222), job 159142512632, exact commit `7d8da10d0ef201cbc562785426a49fceb52cb5d0`. Artifact 17734096499 downloaded, ZIP integrity checked, SHA256 `ae8099c71a6894dc21f44464eec1e5d0df006bfb3da559971f4326a5fa5567ac`. Windows Server 2022 AMD64 Family 25 Model 17 Stepping 1. Actual workflow logs and matching artifact report: 108/108 CTests, 119/119 unchanged factory states, 1344 isolated FFT cases, 140 previous/adjacent, scalar/wide compact and four/wide matched 24-bit WAVs each bit-identical, 97 compact unaffected and 127 raw triangle unaffected WAVs bit-identical. Zero tracked allocations. Full two 16-tap oscillator stacks with peak 24 active and 16 release tails.

The actual 48k A5 isolated raw triangle folded 400 Hz peak reduced from -69.8556 to -123.9060 dBc (54.05dB), exceeding both the 30dB removal and -95dBc absolute gate; 48k-host 4x reference -110.3491dBc. First odd in-band harmonic ratios matched actual 96k-host 4x within 0.111dB. Ninth/eleventh corrected -37.4889/-40.9453dBc vs higher-rate reference -37.3862/-40.8352. Existing clean compact gate and exact unaffected-path nulls preserved. This is demonstrably less folded energy, not a blanket tonal cut. No subjective listening result, no assertion of overall musical equivalence.

Same-binary mirrored passes: 60,694 callbacks per mode, 24 cases. Equal-case mean:

| QA mode | mean ms | wall misses | zero-miss cases | p99.9 half-deadline cases |
|---|---:|---:|---:|---:|
| 4x | 2.454711 | 27126 | 4 | 2 |
| basic 1x | .724894 | 2 | 23 | 16 |
| previous HQ | .801675 | 4 | 22 | 14 |
| adjacent HQ | .797596 | 0 | 24 | 14 |
| scalar compact | 1.279394 | 4660 | 16 | 7 |
| four-lane compact | .842747 | 16 | 23 | 12 |
| wide compact | .834515 | 2 | 22 | 14 |
| scalar triangle slope + wide compact | .870987 | 12 | 22 | 12 |

Wide plus slope is 64.52% lower equal-case mean than 4x on this runner, but **not release-passing**. In case39 high raw triangle overlap: previous wide -> corrected raw mean 1.380095 -> 2.16586ms, p99.9 2.3591 -> 2.9492ms, max 2.8478 -> 3.7679ms, wall misses 1 -> 8 of 4500 (deadline 2.6667ms). This measured cost motivates triangle stack SIMD, not a hidden quality cut. The other four misses are shape37 case23, mean 1.78446 -> 1.794435ms, p99.9 2.1099 -> 2.6759ms. All 12 misses occurred without MIDI events at 24 active/16 released. Same-pass peers matching active/released/MIDI group: median wall 1.391x, raw scheduled cycles 1.392x, cycles/ms 1.001x; no definitive thread CPU or scheduler explanation. 384 timing rows, 980 audio metric rows, harmonic/parity/paired benchmarks and miss evidence archived. Previous adjacent HQ in this run had zero misses but is not equivalent to the compact and raw corrections. 25 relative-band review flags remain for candidate, not established perceptual failures; prior identified folded subfundamental peaks distinguished from intended harmonics. Mixed/warp nonlinear quality, dry and musical listening and full matrix still open.

## Candidate: original bounded AVX2 raw triangle correction

Maintain existing slope table, double phases, positive detune and independent local spread, same per-lane exact interpolation fraction (double coordinate, integer index, then float fractional conversion), full tap weights and sequential accumulation. Vectorize four phases/corrections/gain computations at once, across the full 16 taps. For disjoint support extent <= .25, only the nearer of the two slope jumps is nonzero; sign retains positive/negative correction. For nearest periodic support extent <= .5, evaluate both slope jumps. For .5 < extent <= 1, both opposite distances for each slope are included. Any unsupported rate, phase or mixed group crossing .5, or extent > 1, retains the complete scalar periodic path. Adjacent guard-padded pair loads via memcpy avoid gather latency/alias UB. No table quantization, asset allocation, reduced taps, differing gain or tails. Existing CPU capability check; portable and production 4x unchanged. QA-only toggle and old corrected scalar path retained for actual ABBA.

Local GCC x64 (not native MSVC), actual newly compiled NativeEdgeQualityCore with 300,000 randomized + 40,000 persistent moving stacks exact double phase and float mid/side parity, prior test groups and 18 triangle Fourier checks pass. Standalone paired 48x16x2400, six mirrored pairs static transpositions -12/0/+12/+24 median 10.19565->7.7615/13.1447->8.004665/17.60815->8.74308/22.0747->10.94565ms, savings 23.87/39.10/50.35/50.42%. Moving offset 11.4585->8.18209/14.93685->8.53124/19.10435->9.140775/24.46815->11.6534ms, savings 28.59/42.88/52.15/52.37%. Source-only kernel benchmark, not actual processor or runner timing, no release claim.

## Native CI

Retain eight previous modes and all 24 cases; add triangle-vector mode mirrored twice and case40 actual high raw triangle overlap with automated osc1/2 detune every four blocks and note-local retrigger LFO detune route (not sample-offset host automation). All 141 WAVs (previous 140 plus moving case), same full 24/16 overlap. Existing cross-mode and fold gates remain, added all scalar corrected/vector waveform parity (null <=-90dB, peak <=2e-5) and exact native Core checks. Native isolated paired triangle benchmark also archived, old full regressions and 119 factory audit unchanged. All actual results required, investigate failures rather than relax gates. No production package. Shape37 overlap/other note-level costs and warp/nonlinear motion quality next; native 1x remains explicit diagnostic, production 4x until transparent validated equivalent approved. Mac unavailable on prior four standard runner attempts; no paid or blind repeats. Windows independent release only once full objective, installer and plugin gates succeed. Real DAW playback, Intel Mac and subjective testing not yet performed.
