# Fused note-cohort source + full-rate bounded math research
New scoped Windows candidate only. No production VST files, installer,
factory state, FX, filter rate, or original max unison changed. Original
Gin-derived time-axis source/reference mode 1, exact fused cohort mode 4
and explicitly approximate mode 5 run in a mirrored 1/4/5/5/4/1 same
binary. Single tap per oscillator first, then eight per oscillator. 
Mode 4 uses an immutable flat mirror of prepared bandlimited saw/square
tables (existing BSD3 Gin-derived source), independent double phase,
AVX2 across **notes** not taps or time, ascending tap accumulation per note,
fused into original analogue downstream at each age. No second source
tile transpose in complete cohorts; exact tap-lane/time fallback in
partial cohorts. Vector signature pitch profiles preserve the original
arithmetic including final explicit state. Source age and per-note phase
are unchanged. Mode 5 deliberately reassociates stereo gains using shared
per-age weights, bounded sine and exp2 polynomials, immutable bounded
tanh interpolation table with fallback outside +/-4, and vector
pitch multiplier. Original libm exact reference retained. Same bounded scalar
math for partial cohorts and same phase recurrence, no reduced control
or audio rate. Table prepared before callback; no production change.
Default rounding nearest; actual native direct checks mandatory. 
Local independent full-grid verification (GCC -O3 -mavx2 -ffp-contract=off
-fno-fast-math, exact source coverage instrumented, previous to additional
vector-math reporting and explicit off-callback table odr-use): 144 rows,
113904 raw traces, 24 actual raw f32 SHA/length, 24 exact reblocks, all
mode 1/4 PCM and enumerated state exact, mode 5 repeat exact and reblock
exact to its own reference. 155,516,928 stereo components, 9,844,425,072
actual source evals. Full source-cohort evals mode 4/5 each 352,356,864
single and 2,818,854,912 eight. 24 active, >=16 released, 32 on/off/retire,
fully silent end, zero tracked callback allocations/deletions.
Mode 5 worst relative raw residual -139.719 dB single, -136.293 dB eight;
max abs 2.98024e-7, max error step 4.17233e-7, max circular phase delta
9.13536e-12 cycles. Illustrative narrow numerical screen only, not
absolute aliasing or subjective proof. All per-mode hashes from actual
repeated same binary; no cross-platform bit-equivalence claim for new
approximation to original libm.
Local full mean median reductions 1→4→5 (relative to 1):
single +11.84%, +43.54%; eight +31.20%, +50.76%. Eight mode 5
range +41.37..59.13%. Full callbacks 7452/mode/taps; single misses
3509/2674/690, eight 4788/3764/1017. Eight 96k128 mode 5 mean
1.23465/1.42920ms vs 1.33333 deadline, 239/415 of 1272 missed;
96k256 mean 2.55089/2.44825 vs 2.66667, 153/104 of 634 missed.
Local wall-time tails contain scheduler noise; not native or DAW proof.
Exact source and bounded math are tested separately for attribution.
Prior local mode 2/3 tap-lane-only experiment retained for comparison.
Direct test and actual final instrumentation smoke reports included.
Current scoped native workflow uses original-libm direct/kinetics gates,
Gin direct table/distribution, bounded math direct domain test, actual
mirrored full dry core with positive fused coverage and vector-math
fallback counters, exact current baseline vs previous native mode 1
hash/input/state, exact candidate mode 4, mode 5 repeated/reblock and
bounded residual/step/phase/RMS/mono/correlation, zero RT alloc, actual
deadline stats. No silent promotion. All real factory/DAW/host output/
long-tail/installer/state/rollback and release qualification still pending.
