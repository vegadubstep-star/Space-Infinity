# Full-rate age-major packed cutoff candidate (diagnostic only)

The previous measured note-major prefix scheduling was rejected (median full
callback change -1.98% for its bounded arm). Whole-rate 2x and 1x were also
rejected: neither met all CPU deadlines or the numerical quality screen.
Previous sampled stage attribution identified the note-control prefix as the
largest marked interval, but those measurements are not whole callback timing.

This candidate reconstructs the actual processor from the current scoped
injection chain, not the standalone synth. Mode 71 remains the existing 4x
bounded time-tile reference; mode 111 sets a separate test-only flag and retains
source mode 8, both full eight-tap oscillators and all original age boundaries.
No default, legacy source, version, factory file, rate, pressure, tail, FX,
oscillator geometry, MIDI order, or latency setting is changed.

Within the existing AVX2-runtime-guarded complete eight-note cohort, for each
internal age, perform the original local LFO/memo, note-control prepare, filter
envelope and life-phase updates in ascending lane order. Snapshot their
age-local dependencies (including memo-owned copies, and the original
pre-glide key-tracking input). Compute the original cutoff expression and
cutoff smoothing in eight lanes with the bounded sine/exp2 policy; exp2 here
is an additional approximation compared with the mode 71 exact cache. Resume
the original per-note coefficients, envelope, glide, drift, phases, gain,
sub/foundation and downstream packets. Original coefficient function and all
subsequent source/analogue/filter/post/FX processing retained. Mix order remains
original. Source/primary/tail state ownership and tile fallback remain original.
No state is entered in the exact scalar exp2 cache while using packed cutoff.
Shared cutoff or invalid context takes the original full group before changing
state; a nonfinite lane after the early phase uses the original scalar
continuation without repeating the early phase. That unexpected condition is
counted and rejects the candidate. All ages stay inside existing guarded tile
boundaries. This is not a shipping architecture; no untested route is enabled.

## Local proof and limits

Reconstructed the actual native source and all predecessor script anchors from
the exact repository commits in order; the new transformation, test CSV and
CMake anchors passed. Python compilation and workflow YAML parsing passed.
Separate scalar/AVX2 C++17 GCC translation units, contraction disabled, assertions
enabled: 2,097,152 independent lane comparisons exact vs bounded scalar; max
target error relative to original libm 1.96945e-7 (0.015625 Hz). Added 4,718,592
chronological synthetic lane ages across three internal rates, 4,618,200 packed,
100,392 scalar fallback, identical bounded scalar/vector cutoff/control state,
4,618,200 untouched exact-cache checks, maximum smooth difference vs original
exp2 0.000976562 Hz / 1.20668e-7 relative. The chronology fixture tests the
cutoff recurrence/cache, not the complete processor or its envelopes/filter.
Isolated timing is in chronological-local.log; copying/guard/whole processing
cost may outweigh the kernel gain. No Windows processor compilation or audio
assessment has yet occurred for this candidate.

## Native qualification of the research arm

Actual MSVC direct lane/recurrence gate plus the same six revoiced real
factory patch probes, 44.1/48/96k at 128/256 samples, 24 active/16 released,
full 8x2, dry/wet, static/moving detune and the same explicit scan removal,
controlled melt, and 6.4-second duration as the rate diagnostics. Four mirrored
timing passes 71/111/111/71 followed by separate count-only passes (sampled
profiling, never included in timing summary). Verify both repeats and actual
complete raw 6.4s mode71 hashes plus original 3.2s prefixes, semantic input,
cross-mode lifecycle and latency, source/melt/tail/tile and positive packed
full-overlap coverage, rejected-lane and invariant failures zero, allocation
and free counts zero. Direct host-audio residual plus RMS/mono/correlation,
max error/step and spectral band results; same strict numerical screen,
no fitted alignment. Report actual callback quantiles and misses, tails
remaining at the end and sampled stage attribution. A sound/CPU failure is
negative evidence. Even success here does not qualify legacy playback, the
authored Warm-Core bank, complete tails, broader sample rates/routes/alias
tests, subjective sound, native DAW, install/rollback or final ZIP.
