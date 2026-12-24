# Clean saw mirror/PWM source experiment — non-distributable 0.9.28 QA

The prior actual full-rate guarded note-dependency experiment is recorded in
[LEGACY-NOTE-DEPENDENCY-RESULT-0928.md](LEGACY-NOTE-DEPENDENCY-RESULT-0928.md).
It preserved all 314 recorded PCM pairs, 108 native tests and 119 factory
inputs but still missed 46,782 full-overlap no-MIDI deadlines in both modes.
Neither the whole-engine 1x nor 2x experiment is an approved sound-equivalent
replacement for 4x. The production default remains 4x. No installer produced.

The new experiment injects a patch **only in the explicit tag's CI checkout**;
normal source and normal full QA workflow remain unchanged. Original
mathematical plain saw at scan zero, clean mode, mirror and PWM with uniform
stack amounts only: each piecewise linear shape has the wrap value jump plus
opposed slope jumps at wrap and at the internal breakpoint. Reuse the original
clean StepTable and its reverse-integrated slope response, summing all periodic
overlaps, including the dense/high-register case. AVX2 packed step/ramp loads
and four double phase lanes retain all sixteen positive taps, original gains,
stereo weights and accumulation order. Other shapes, raw mode, nonzero scan,
per-tap spread, FM, sample, nonlinear routes and production are not replaced.
The vector path keeps original conservative positive phase-step proof; other
eligible tap configurations use the scalar research function. The environment
flag and immutable table preparation occur outside the audio callback.

Prior standalone GCC results and rejected lattice alternatives are preserved
under research-warp-rate-bank-0928 and research-warp-factor-0928; for the packed
vector one million scalar/vector sample comparisons were exact and synthetic
median low/normal kernel gains were 37–51%, +12 ~23–25% but +24 regressed
~6–9%. Not actual processor CPU or equivalence. Frozen per-sample breakpoint
approximation is **not** a time-varying event solver; earlier moving PWM model
errors reached around -55 dB relative waveform RMS. No arbitrary modulation
sound proof. This is exploratory, not a candidate that passed gates.

Dedicated Windows diagnostic, same binary A/B/B/A at native HQ, original 4x
reference separately: two explicit 48k/128 stress scenarios 46 held detune and
warp and 44 block-automated amounts/detune plus voice-local LFO. Same 6 second
overlap stimulus (8 newly held plus 16 releasing voices; two 16-tap oscillators).
4500 callbacks per pass, raw callback traces, per-case percentile/slack/misses,
allocation and voice coverage; separate untimed route-count pass must exercise
both full16 mirror and PWM for each scenario. In addition 84 stationary probes
for each native mode, and 168 original 4x probes at 48/96k hosts; 78 untouched
native PCM pairs must remain exact, six target pairs must change. Actual
spectral/level/crest/mono/stereo/step/harmonic metrics and WAVs retained;
common 20k band and nominal harmonic separation are not a full alias
decomposition. Higher-rate legacy reference is not ideal and coincident folds
cannot be isolated; no cross-rate null or subjective/DAW claim. Full release
tests and preset audit are not duplicated on this narrow experiment and are
mandatory before any actual integration/release. No quality or CPU gate
relaxation, no hidden quality or voice reductions, no paid service.
