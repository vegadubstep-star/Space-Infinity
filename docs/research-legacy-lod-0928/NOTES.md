# 4x-preserving legacy warped-table LOD investigation — local only, not integrated

Actual native-rate warp and nonlinear reference gaps in run 51531031965 prevent
using the native-rate whole engine as a production-quality equivalent. Instead
investigate speeding the existing full 4x warped/table path without altering
its waveform, sampling rate, original mip selection, scan interpolation or
tap count. This prototype is **not** an alias improvement, not a replacement
for native-quality research, and not a native timing measurement.

The actual source at 99829bdaa8274013c7f59c01e4b88acf7d7986b8
(native-vst3/Source/VectorWarp16.cpp) uses per-lane double libm log2 for mip LOD
when input bandwidth x = abs(step)*1024 exceeds 1. On full 16-stack legacy
uniform moving detune/scan or warped sources, the existing vector phase and
mip read path can spend up to 16 libm calls per stack. Only a separately
measured same-rate comparison can establish real savings. Preserve base
reference exactly and retain native 1x paths unchanged.

Candidate extracts exponent and mantissa, reduces mantissa into
[1/sqrt(2),sqrt(2)], evaluates ln(m)=2*atanh((m-1)/(m+1)) with odd terms to
degree 19 in double AVX2, then divides by ln(2). |t| <= .171572875; analytic
truncation bound 1.187e-17 for log2, not a bound on the entire floating-point
computation/libm on arbitrary CPUs. Guard: after candidate float conversion
compute nearest predecessor/successor midpoints in double. Use original
scalar log2 for any lane within 2e-13 of either rounding endpoint, preserving
reference for numerically ambiguous cases. All low/high clipped lanes
retain original 0/8. If only 0–2 lanes need nontrivial LOD, dispatch the
original reference routine (v2 narrowed sparse guard). This relies on
normal round-to-nearest; native compiler/rounding behavior and actual
WAV parity are still required, do not claim formal bit equality cross-platform.

Actual local GCC -O3 -std=c++17 -ffp-contract=off AMD EPYC 9V74:
- 12,640,252 per-lane comparisons against scalar reference exactly equal,
  including 6.6M adjacent binary64 inputs at sampled float midpoint
  boundaries, powers of two, tiny rates and clipping endpoints.
- 600,000 randomized full16 vector stacks, all warp modes 0–4, random
  detune, phases, frame scan and PM derivative: exact double phases and
  exact sequential mixed float mid/side against original implementation.
- Paired six mirrored repetitions 48 x 16 x 2400 renders, synthetic random
  immutable table bank, static/morphed frame, three base rates and moving
  warp/detune. Combined baseline/candidate translation unit: 29/30 median
  kernel improvements (0.02% negligible regression low-rate mip-zero
  plain), range 1.75–17.11% faster in improving cases. Plain dynamic
  table .0025 ratio 18.525->15.450 ms static (16.60%) and
  20.512->17.218 ms scan .37 (16.06%). Mirror .0125 scan21.782->19.185
  ms (11.93%); PWM .0025 scan22.261->18.452ms (17.11%); FM .0025
  scan20.987->17.759 ms (15.38%). Local kernel only; actually 4x callback
  improvement, deadline misses, compiler/CPU parity and compatibility
  unknown. v1 low sparse processing regressed up to5.79%; v2 sparse
  fallback retained. No hidden quality changes.

Reproduce using source and bench/lod-test in this directory. Combined
draft source in ../../next/draft/native-vst3/Source; compile only VectorWarp16.cpp
with -ffp-contract=off and no whole-target -mavx2, then link each test.
Source-only draft processor flag defaults false; 4x-only use when explicitly
selected by test, no rate or production change. Local Python syntax and text
anchors checked. Draft scripts/run_legacy_lod_0928.py compares 4x baseline/
guarded/guarded/baseline full prior 31 cases + two new 24/16-release cases 44
and 45 for full16x2 scanned mirror/PWM and FM/sub-FM with per-block changing
detune/warp plus local LFO. All 146 original/new audio fixtures and 168
stationary warp/nonlinear fixtures require exact 24-bit PCM parity. Separate
route-count pass verifies actual candidate paths for both modes (not used
for any timing; calls imply original 16 positive-gain lanes). This draft has
not been native-compiled, run or pushed; no real audio generated here. Native
full regression, 119 factory, prior quality gates and installer are still
required. No job started while active 51560111950 is in progress.
