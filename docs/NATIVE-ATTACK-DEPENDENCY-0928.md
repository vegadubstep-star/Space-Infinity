# Native 0.9.28: attack-stage dependency extension (24 December 2026)

## Verified preceding Windows diagnostic

[Run 51540560825](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51540560825), job 159288203510, commit 8639c3227933e5573fb606c419410d71c105e382, artifact 17753422519. 425,750,086-byte ZIP downloaded and integrity checked; SHA256 b96e6195d711e0e26f9b31bb268ea8e88b77a13e5b4e60b24933cb20b7f22cce. Windows Server 2022, AMD64 Family 25 Model 17 Stepping 1. Native job log and artifact agree: 108/108 CTests, factory 119/119 exact input states dry/wet, zero review, 1,344 isolated oscillator FFT rows. All 143 candidate/prior WAV pairs bit-identical; all previous parity gates passed (143 each prepared, compact vector/wide/mixed and raw-triangle vector; 97 unaffected compact, 129 unaffected raw-triangle). Raw triangle 400Hz fold -123.906dBc, 54.05dB removed; final raw and clean absolute harmonic gate passed. All 30 cases, 74,574 callbacks/mode, no tracked allocations. Full dense overlap configured 16 taps each of two oscillators, peak 24 including 16 releasing; no tap reduction. Per-repeat callback CSV records p50/p95/p99/p99.9/max, deadline slack and counts, paired case summaries, spectral/mono/stereo/crest proxies and exact harmonic/null gates. All traces and WAVs are in native artifact. 25 native final audio review flags vs 4x are unresolved, independent of exact candidate/prior null.

| Mode | Mean of case callback means (ms) | Deadline misses | Zero-miss cases / 30 | p99.9 half-deadline cases / 30 |
|---|---:|---:|---:|---:|
| 4x |3.571711|41060|9|2|
| Basic 1x |1.047909|8630|26|16|
| Previous HQ |1.122380|8633|27|16|
| Adjacent HQ |1.120642|8634|26|14|
| Scalar compact |1.885894|13486|21|10|
| Four-lane compact |1.222596|37|24|14|
| Wide compact |1.207022|37|25|14|
| Scalar triangle |1.257989|66|25|15|
| Vector triangle |1.216262|16|26|14|
| Mixed compact |1.215990|21|23|16|
| Independent note controls |1.209520|26|27|15|

The final mean is 66.14% lower than 4x on this host, but 26 deadline misses and 15/30 half-deadline headroom cases are not a release pass. The native build is a QA probe; production retains 4x. Case41 (two scanning families, full 24/16 releasing, held and moving detune plus note LFO) previous/final mean 2.252065 -> 2.14629ms (-4.70%), worst repeat p99.9 2.5858 -> 2.4958ms, misses 1 -> 0/4500, max 2.5713ms final, deadline 2.66667ms. Not a universal guarantee: prior host was substantially slower and missed repeatedly.

Case42 adds local attack modulation. Previous/final mean 2.202265 -> 2.213295ms, p99.9 2.9109 -> 3.8903ms, misses 6 -> 20/4500, final maximum 4.0039ms. 19 misses in the second repeat (including a burst at callbacks 562-575), one first repeat. All 20 full overlap/no MIDI. Remaining six final misses: five 96kHz/256 frame 16 notes and one high-register clean saw full overlap. Across the 26 misses, median wall/peer 1.442, thread cycles/peer 1.427 and cycles/ms vs peer 0.991, matching same pass/case/MIDI/active/releasing group; raw QueryThreadCycleTime counts not comparable to a fixed CPU time or proof of scheduler causation. Comparable previous/final cases run in mirrored order. No claim of equivalence between hosts or of all glitches solved.

## New focused candidate: stage-dependent attack only

In case42 the previous conservative all-or-nothing route proof excludes local target 4 (attack) even though local detune and scan are the only other routes. Preserve all LFO states, per-sample modulation, exact attack trajectory, phase, width, filter state, envelopes and release tails. Extend the QA-only proof to target 4 plus 2/23; all other configured targets, even disabled-route conservatism, retain fallback. Share the independent note controls/mixer/cutoff/noise under the prior predicates. Attack is consumed only while the corresponding original envelope is attacking (curved stage 0, or noncurved !decaying; never on release). Compute the exact moving attack and legacy attack step there, including zero-modulation path. Use the existing prepared per-slot time packet when timing smoothers are settled: override just the envelope attack step with the exact original seconds-to-step expression. Hold, decay, sustain, and release still progress every sample, both sub variants preserved. Disable full local control cohort preparation for this specific partial proof; fallback otherwise unchanged. No rate/sample quality or production 4x change.

Existing 2M general and 1M independent local detune/scan comparisons rerun; local GCC -O3 -ffp-contract=off additionally 8,192,000 exact moving attack envelope samples (32k randomized trajectories, multiple rates, curves, hold and release; exact output, stage and phase). Native compilation and actual callbacks pending. Add case43 with extra independent note-local cutoff route to explicitly exercise conservative fallback; all 30 previous scenarios, 143 audio fixtures, all earlier gates retained and new 31st case, 144th audio, prior/final mirrored same-binary 12 modes x2, new full final parity and absolute raw/clean harmonic checks, 108 CTests and original 119 factory audit. No new release.

## Separate source-only quality research

Actual previous stationary native-vs-96k-host-4x tonal disparities in mirror/PWM, FM and nonlinear filters (see NATIVE-NOTE-DEPENDENCIES-0928.md) remain a release blocker. See research-static-warp-0928/NOTES.md and its code and CSVs: 252 standalone constant phase-warp mathematical clean saw cases, original clean bandlimited step plus reverse-integrated slope residual. This is NOT current plugin audio, no actual CPU, no subjective or moving-unison equivalence, no production adoption. At 48k881Hz .75 mirror -17.13 -> -129.05dBc, PWM -14.73 -> -126.61 vs unfiltered mathematical waveform (not legacy mip); corrected worst -117.75/-107.95 across measured cases. Moving warp numerical probes require further validation; instantaneous relative crossing speed is approximate. Fast modulation needs exact event treatment or separately validated higher-rate processing. FM, scanned families and nonlinear quality still unresolved. Direct six-point SIMD coefficients research (rejected) preserves phase but is slower in 13/16 synthetic cases; not integrated.

Release remains gated by transparent, versioned production-equivalent sound, actual worst-case deadline testing, original factory full tests, plugin/installer install/upgrade/uninstall and archive verification. No DAW or subjective listening performed. Last Mac actual quality run still missed 1,524 deadlines with 1,499 CPU overs; four standard free runners unassigned/cancelled, do not blindly retry or use paid compute.
