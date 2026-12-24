# Space Infinity 0.9.28 — independent full-rate guarded LOD research

## Verified preceding native diagnostic (not release)
Run 51560111950, job 159352961107, commit 99829bdaa8274013c7f59c01e4b88acf7d7986b8, artifact 17762860609, 486114967 bytes, exact SHA-256 c31d6aebeb64b0d77e2f038f0197f17208cd0048ce51c86751feecbd4268fef3; downloaded and ZIP CRC/integrity verified. Windows Server 2022, GenuineIntel family 6 model 207 stepping 2. 108/108 CTests, 119/119 original factory dry register/wet mid-note states, zero review, 1344 isolated spectral cases, all 144 candidate/prior WAVs exact PCM (zero peak/null). Full 16 taps per oscillator, 24 active including 16 releasing, zero tracked allocations. 79,074 callbacks per mode.

Equal-case callback mean, milliseconds, in factor order 4x/basic1x/priorHQ/adjacentHQ/scalarCompact/fourLane/wideCompact/scalarTriangle/vectorTriangle/heteroCompact/noteShared/attackShared:
3.977495/1.190276/1.257546/1.246992/2.256387/1.368090/1.340238/1.404758/1.361046/1.357597/1.333226/1.336809.
Deadline misses: 48952/11952/11999/11824/22204/4458/182/2457/220/313/144/176.
Final 23/31 zero-miss, 11/31 half-headroom; 66.39% lower equal-case mean vs 4x, but final candidate slightly slower than prior note-shared mode. Not releasable.

| Case | Prior -> attack-shared mean ms | p99.9 ms | misses |
|---|---:|---:|---:|
|41 dual scans/local detune|2.12969 -> 2.13838|3.7774 -> 2.8217|33 -> 16|
|42 extra local attack|2.18905 -> 2.21108|3.6079 -> 4.2984|21 -> 51|
|43 extra local cutoff fallback|2.34853 -> 2.37139|4.0480 -> 3.0385|77 -> 90|

Full overlap deadline 2.66667 ms. Final misses include 171 no-MIDI full 24/16 and 4 MIDI-bearing full 24/16; one at 16 active. Matched within pass/case/note/release/MIDI peers median wall/cycles 1.2065/1.1903x, cycles/ms .9996x, no proof of scheduler cause. Prior and final raw triangle fold -123.9060 dBc, 54.0504 dB reduction. Clean triangle harmonic absolute and parity gates pass. 25 audio review flags remain. Earlier actual FM/mirror/PWM/nonlinear native-rate reference discrepancies remain unresolved, so do not silently ship the native path. No subjective sound or DAW proof. Archive has 744 timing rows, 372 summaries, 1584 audio metrics, final matched miss traces, parity and full test/audit diagnostics. Complete all-mode miss traces retained locally and reproducible from verified artifact.

## Candidate: preserve full 4x
Full production 4x remains unchanged by default. The independently selectable QA-only guarded LOD candidate retains the original 4x oversampling, all phase, full 16-stack unison, frame/LOD interpolation, gain, stereo and release processing. It replaces expensive dense per-lane log2 with AVX2 double range reduction and odd atanh degree-19 evaluation, using original libm near ambiguous float rounding boundaries (±2e-13), clipped endpoints, or sparse lanes. It does not claim better antialiasing; it seeks original sound exactly. No changed factory inputs, no new source assets or paid service. Local 12,640,252 exact per-lane comparisons and 600,000 full-stack exact phase/mix, synthetic 29/30 median gains 1.75–17.11% (one -.02%). New compiled local actual VectorWarpCore also passed 1M exact full stack and 1M midpoint/adjacent LOD comparisons under GCC -O3 -ffp-contract=off. This is not a native MSVC or processor cost result. See research directory for kernel CSV and methodology.

One independent Windows research workflow [qa-legacy-lod], full 4x ABBA same binary on all 31 prior plus two full moving warped overlap scenarios (33), exact 146 stress/isolated PCM and 168 stationary 4x warp/nonlinear PCM, separate route count only (not timing). Original native-rate QA source unchanged; don't repeat its entire 12-mode run merely for this 4x-only experiment. Full 108 native CTests and exact 119 factory audit on explicit 4x guarded QA default still required; production flag off; original full-mode workflow default, acceptance gates and production unchanged. Native compile/callback/parity results pending. No packaging, subjective or release claim.
