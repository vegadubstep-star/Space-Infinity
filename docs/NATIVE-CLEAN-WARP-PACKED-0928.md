# Exact packed step/ramp interpolation follow-up — CI research only

The actual first clean warp source experiment is documented in
[NATIVE-CLEAN-WARP-SOURCE-RESULT-0928.md](NATIVE-CLEAN-WARP-SOURCE-RESULT-0928.md):
stationary plain clean saw mirror/PWM source improves strongly against native
HQ and higher-rate legacy references, but moving sound is not fully solved,
and p99.9/deadline misses are not acceptable. The production 4x source is
unchanged. No other warp or source, nonlinear stage, envelope or rate is
altered by this follow-up.

This version keeps the same mathematical source and every periodic overlap.
Immutable aligned rows {step, ramp, nextStep-step, nextRamp-ramp} calculated
before callback, two adjacent indexed packed gathers replaced by four
aligned contiguous 16-byte loads and a 4x4 transpose, retaining exactly the
same rounded float deltas, multiplication/add order and double phase,
gains, stereo weights and accumulation order. Scalar branch remains original;
only the existing proven AVX2 full16 path selects the experiment. Separate
environment opt flag read in prepare, not callback; previous packed baseline
and new candidate in one binary. No omitted overlaps, approximation, LUT
coarsening, reduced taps, tail cut or hidden quality change. Standard workflow
and tracked production plugin sources remain unchanged; CI injection gated
by explicit research-only tag as before.

Local GCC x64 -O3 -mavx2 -ffp-contract=off, one million random sample
bit comparisons old packed vs new: 0 mismatch. 48 notes x16 taps x2400 frames,
six alternating pairs across mirror/PWM, static and changing amount/phase step:
median isolated reductions 12.83–22.27% over old packed (repeated array-based
exact-row benchmark); original plain struct trial 13.08–20.95%. A second
<=1 support branch had 0 mismatches but regressed most medians up to 5.87%:
rejected. All source and CSV under research-warp-packed-0928, no binaries.
Standalone actual research translation unit GCC compile passed. Not native
MSVC performance or quality proof.

Native test compares B/C/C/B (previous analytic packed vs new exact layout)
at 48k/128 and 96k/256, held and block-automated + local LFO, same 6s stimulus;
each pass 4500 callbacks full 16x2, actual 24 active/16 tails and zero
allocation. Raw traces, pooled/per-pass and full-overlap metrics, separate
counted pass in both modes/hosts checks exact route counts and actual
selection. 16 same-rate stress PCM records must be identical within their
case/rate and all 84 stationary B/C native PCM pairs exact. Higher-host-rate
96k4x held + moving reference separately to improve high-rate comparison
(same block duration; modulation/decimation can differ, no null or ideal).
Actual spectra, levels, correlation and sample steps reported. This is
precisely an optimization of the prior **research waveform**, not parity
against production 4x or evidence of arbitrary moving quality. Full original
regression/factory and performance/sound gates still mandatory before
integration. No installer or paid service.
