# C18 packed scalar table substitution — rejected

The exact source headers `BuiltinFrameRead.h`, `PackedMip0.h`, `PackedBuiltinMips.h` were retrieved from C17 main commit be585dbe24f5682df3053c4e16d3aecc3b652519 and Git object hashes verified. C17 native ARM full packed-table experiment failed exact output on most cases, so this independent approach preserves the scalar fallback's original phase update, expression order, Nyquist check and compiler contraction policy, substituting only immutable packed table data. Existing full positive top-mip 16-tap renderer is unaffected; not a production dispatch.

Local x86-64 AMD EPYC 9V74, GCC 14.2.0. Build:
`g++ -std=c++17 -O3 -ffp-contract=off Probe18.cpp -o probe-off`; `./probe-off parity-only`.
`g++ -std=c++17 -O3 -mfma -ffp-contract=fast Probe18.cpp -o probe-fast`; `./probe-fast > probe-fast.csv`.

Both builds 1,211,072 stack calls and 10,212,864 tap reads, zero phase or mix errors. Counts 1/4/7/8/12/16, morph, all mip levels and near Nyquist, zero gain/width and sequential motion. This is local GCC exactness, not native Clang/ARM proof. Repeated ABBA on the fast-contraction build, 24 combinations (8/24 notes, 3 base rates, static/modulated, frame mix 0/.37), 2 ABBA each, 128 callbacks of 512 internal samples per arm. Isolated kernel timing, not JUCE or native plugin callback. Positive gain means faster:

| Metric | median paired gain | positive pairs /48 |
|---|---:|---:|
| Mean | -6.89% | 5 |
| p50 | -6.52% | 4 |
| p95 | -5.83% | 11 |
| p99 | -3.19% | 20 |
| p99.9/max (128 blocks per arm) | -9.46% | 19 |

Non-top mip workloads typically slower, paired means vary. Cache/extra layout and code generation likely contributors, not independently measured. Do not run a full CI/native parity test for this regressing kernel; no source promotion. Continue investigating substantial full note-level and oscillator-path work. Raw CSV preserved for reproducibility.
