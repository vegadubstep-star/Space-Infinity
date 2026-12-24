# Exact phase-step packet and smaller table investigation (local only)
Standalone GCC C++17 AVX2 -O3 -ffp-contract=off; 300k full 16-tap phase,
mid and side comparisons zero bit mismatches including changed detune.
Block-local packet keyed by exact rate/detune, only caller-proven
invariant ramp and geometry. Stores exact computed per-tap step, support
and inverse, not approximate reciprocals or pitch rounding. Synthetic
48 notes x16 x2400, six mirrored pairs, actual stress chord pitches with
0/+12/+24 transpose, at both host rates. Held median 5.15–8.26% faster
in isolated kernels, moving 0.06–1.38% faster with constant per-frame
rebuild, not worthwhile; actual candidate only allows held zero-local
detune and stable whole-block rate ramp, else original evaluator. No
actual processor timings or change to production.

Separate rejected smaller-table cubic approximation: 8/16/32 points per
sample, 6.2/12.4/24.6KB table, million random sample relative error
-103.83/-111.61/-115.72dB, max absolute .000227/.000130/.0000582.
All 72 timing medians slower by 15.5–30.5%, median ~19.7–21.4%.
Not integrated or used to reduce quality. Local isolated synthetic
benchmark only, no actual callback or auditory claims.
