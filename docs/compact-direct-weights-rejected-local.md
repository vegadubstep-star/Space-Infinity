# Direct six-point weights trial (rejected)
From existing compact SIMD interpolator, factor its current symmetric
six-point formula into six weights shared across band/scan reads. Exact
double phases in 100k random tests, mix max mid/side 1.19209e-7/5.96046e-8,
aggregate change -140.474 dB. Same GCC x64 six paired 48x16x2400 frames,
16 cases, mostly regressions (13/16 slower), strongest -5.43% gain
(5.43% slower). A few uncertain gains, not a solid improvement. No native
callback evidence, no integration.
