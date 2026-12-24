# Native edge/compact DSP: raw triangle slope experiment, 24 December 2026

## Verified previous native Windows evidence (not release approval)

Run [51486882302](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51486882302), exact commit `00bef9523824fffcfc67d10e86c680bbf69dab3d`, Windows job 159112810929, artifact 17730422898. Downloaded and checked archive integrity; SHA256 `1678a4816a6653ae3f708a0a1a348241d000383af0f042afbe7f3af33adb1c2f`. Windows Server 2022, AMD64 Family 26 Model 2 Stepping 1. Actual workflow logs and included test logs verify 108/108 CTests, 119/119 unchanged factory inputs, 1344 isolated FFT cases, all 139 adjacent previous/new, 139 scalar/wide compact, 139 four/wide compact, and 97 unaffected audio fixtures pairwise bit-identical at 24-bit capture. No tracked allocations, peak overlap 24 active including 16 releasing, both oscillators full 16 taps.

Same-binary mirrored passes, 56,194 callbacks per mode, equal-case mean (not pooled callback median); timing and spectral CSVs and exact parity outputs accompany this commit:

| QA mode | mean ms | wall deadline misses | zero-miss cases /23 | p99.9 half-deadline cases /23 |
|---|---:|---:|---:|---:|
| 4x | 1.807667 | 20281 | 4 | 2 |
| basic 1x | .541603 | 1 | 22 | 18 |
| previous HQ | .613568 | 9 | 21 | 14 |
| adjacent HQ | .610522 | 5 | 21 | 13 |
| scalar compact | 1.028137 | 4469 | 15 | 9 |
| four-lane compact | .657487 | 42 | 20 | 13 |
| wide compact | .651844 | 20 | 19 | 14 |

Wide is 63.94% lower mean than 4x, 0.86% lower mean than the four-lane candidate in this actual paired run. It is not a universal real-time fix. Mixed-family case 23 (shape37) four->wide mean 1.548825->1.450905ms, worst repeat p99.9 3.8083->3.3527ms, max 3.8644->3.6729ms, 35->11 misses /4500, deadline 2.666667ms. Clean saw case23 4->6 misses, high clean saw 0->1, high raw pulse 3->0; 96k128 saw two additional misses at 8 active, none released. 17 misses in full overlap, two MIDI-event-bearing; median wall/cycles ratios vs same-pass/case/active/released/MIDI peers 2.321/2.299, normalized cycles/ms 1.002. Raw cycle data are not thread CPU time or proof of scheduler cause. Native isolated wide kernel gains 2.29–6.60% vs four-lane. Do not conflate with stage or processor timing.

The compact clean triangle harmonic gate again reproduced: previous ninth/eleventh at 48k/A5 -39.7661/-43.2215dBc; compact -37.4804/-40.9318, actual 96k-host 4x reference -37.3864/-40.8356 (errors -.094/-.096dB). 25 body-review flags remain, all isolated high A5 subfundamental 120–500Hz. Six strong raw saw/pulse original 4x folded harmonics explained by earlier run, not actual intended bass loss; do not treat the others as settled perceptual quality. Prior measured native onset ratio .756->.00961, all original gates retained. Mixed waveform warp and nonlinear differences still unresolved.

## New isolated raw triangle quality target

The previous actual render exposed a raw unwarped shape3 48k A5 400Hz peak -69.8556dBc vs reference 4x -110.3491dBc: odd 55th harmonic folds to 400Hz (55*880 - 48000). 240Hz also matches another odd folded harmonic. This is independent of the clean compact mip changes. Fix slope discontinuities directly, without a blanket EQ or damping the whole oscillator. No proprietary source code or music assets.

The original diagnostic raw polyBLEP step table has a normalized Blackman-windowed sinc radius 16 samples and cutoff .42. Reverse-integrating its signed residual gives a symmetric continuous slope correction table. Add 8*increment*(periodic ramp at phase-.5 minus periodic ramp at phase), retaining all overlapping periodic terms. Nearest-edge support branches avoid unnecessary work; full periodic fallback handles higher increments. The 4098-float guard-padded immutable table is eagerly initialized by native QA preparation, never rebuilt on the audio thread. Zero increment retains raw value, >= Nyquist returns zero in the new diagnostic route. Subnormal correction below representable float is bypassed to avoid reciprocal overflow. No change to 4x, basic 1x, clean/scan/warp/sample paths, phase advancement, weights, stereo or voice allocation. Full unison and single/stereo-width taps use the same slope renderer. Raw saw/pulse and compact renderer unchanged. Diagnostic toggle is separate from the compact toggle; production default remains 4x.

Local actual compiled C++ float core, 18 coherent tests 44.1/48/96k x 110–3520Hz, odd in-band harmonics 1–11 below .32*rate: worst intended harmonic error 0.000787dB against analytic ideal; 48k880Hz 400Hz fold -69.3738 -> -168.996dBc (isolated mathematical oscillator, no plugin). Finite reverse rate, half-period symmetry, zero/Nyquist checks. Existing complete local core including prior randomized tests passes. Earlier source-only double model 18 cases archived. No DAW, real plugin, Apple or subjective result yet for the slope candidate.

Local GCC x64 six alternating pairs, 48 x 16 x 2400 frames, scalar periodic reference vs bounded optimized lookup, 12.23–24.27% kernel improvement across transpositions; 1 million randomized phase/rate samples exact float parity. This is not a callback benchmark or comparison to the legacy uncorrected raw waveform. Actual corrected raw overlap may be expensive; no performance claim before native evidence.

## Next actual CI and gates

All previous modes remain, eight diagnostic modes x two mirrored passes. 23 previous processor cases plus full high-register raw triangle overlap (case39), 139 previous aligned WAVs plus actual raw overlap, same 24 active /16 release counts and two 16-tap stacks; original parity comparisons preserved. Compare new slope mode directly with wide compact mode. Added untouched-path aligned parity and separately measured raw A5 400Hz fold improvement >=30dB, new <=-95dBc, harmonic ratios 1/3/5/7/9/11 within 1dB of actual 96k-host4x reference. These are additional not relaxed gates. All previous 108 regressions and 119 factory audits remain, plus local float checks added to existing NativeEdgeQualityCore test. Verify native MSVC build, all quality and callback evidence and actual sustained overlap cost; remediate if needed. No package.

Remaining priorities: shape37 full overlap and note-level cost (use measured stage data); raw/clean/warp/nonlinear separate harmonic/sideband quality and phase continuity; full uninstrumented expanded real-time matrix, GUI/multi-instance/paced regression and native production VST3/installer/install/upgrade/uninstall gates. No release based on QA or average CPU. Windows independent first, Mac only after a standard free runner genuinely available (four prior unassigned cancellations); last actual Apple native still failed deadline criteria. Real DAW playback, Intel Mac execution and subjective listening not performed. No final sound-perfection claim.
