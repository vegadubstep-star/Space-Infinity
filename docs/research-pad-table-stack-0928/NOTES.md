# Exact full-rate pad oscillator table dataflow (local research, 26 December)

Many actual pad recipes use physical wave families 4–9, custom shape 30,
ordinary raw/scanned tables and legacy bandlimited families. Reducing the
whole engine to native or 2x did not pass existing sonic gates. This
investigation instead removes repeated per-tap scalar dispatch and selects
the exact same immutable frame pair and LOD representation for a guarded
full positive 16-tap uniform stack. All four internal frames, phase
increments, weights, addition order, warp and mip interpolation are retained.

* Clean physical: expose original immutable physical bank frame reader;
  cached exact LOD for held geometry, existing dynamic/warp AVX2 core for
  moving uniform geometry. Clean custom retains saved media ownership.
* Raw legacy 4–29 and 31–36, raw custom 30 and non-clean bandlimited 37–51:
  exact original harmonic tables and frame selection. Raw-only vector
  sampler does not touch mip storage or calculate LOD; band path retains
  original increment rather than warped derivative. Raw mirror blends the
  original triangle geometry, not the clean warp transform. Custom retains
  zero-frame always-blend; built-in zero interpolation may return directly.
* Explicit fallback for unsupported/heterogeneous/negative/zero-weight
  routes. No phase, state, allocations, voice or effect reduction.
* Existing legacy LOD and note dependency candidates included separately
  and in combination in the actual quick experiment.

## Reproduction on local GCC

Run in this folder (x64 AVX2, C++17):
```
g++ -std=c++17 -O3 -mavx2 -ffp-contract=off -I. bench.cpp VectorWarp16.cpp AdjacentTable16.cpp -o bench
./bench > bench.csv
g++ -std=c++17 -O3 -mavx2 -ffp-contract=off -I. raw.cpp VectorWarp16.cpp AdjacentTable16.cpp -o raw
./raw > raw.csv
```
The actual vector implementation also compiled without global -mavx2 using
its target attributes. The fixture uses the original physical generator,
custom mip algorithm and raw harmonic formulas, but local standalone FFT
shim (double precision, not native JUCE generation); synthetic scanned and
custom fixtures use the same immutable tables in both modes. Source archive
includes the necessary fixture headers. The original scalar reader in the
raw microbenchmark is explicitly noinline; this is not a callback speed
prediction.

Clean bench: 324 scenarios at 44.1/48/96k host, full internal 4x, held/dynamic
and uniform warps, 24 stacks of 16 phased taps for 1024 frames. All
127,401,984 phase and 15,925,248 mix component comparisons to scalar
reference (shared scalar and vector) exact bits. Isolated median AVX
improvement held 67.3%, dynamic 39.34% (one -37.11% regression), warp
48.25–50.38%; by host rate 48.68/48.77/52.45%. 
Raw bench: 150 scenarios, 48 stacks of 16 for 768 frames, all five warp
modes, dynamic detune/morph including scan endpoints, legacy raw basic,
scanned synthetic, custom 7-/1-frame, bandlimited synthetic. All
88,473,600 phase and 11,059,200 ordered mix comparisons exact bits.
Corrected built-in endpoint selection replay passed all comparisons. Median
isolated improvements respectively 53.33, 57.09, 57.32, 58.53, 47.96%;
one raw-basic scenario regressed 5.65%. The prior more optimistic run
used end-direct selection for synthetic built-in frames, and is superseded. These are source-only results, not whole processor timings or
audible/actual native gate qualification.

See PAD-STACK-QUICK-0928.md for the real native test scope. No inference of
release or pad beta readiness from these results.
