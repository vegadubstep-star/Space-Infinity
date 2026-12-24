# Streaming clean saw + pure sine PM event-deposition research, 2026-12-24

Standalone mathematical test, not a processor change, musical recording,
DAW test, or release. Uses current original clean StepTable. Analytic sine
modulator positions/derivatives known in this fixture only; existing
plugin reads float sine at another oscillator's current phase and applies
real pitch drift, note state, local warp amount and actual phase updates.
General modulator/scan/FM/feedback, motion, sample and nonlinear paths
remain unimplemented. A fixed 26 host-sample latency is explicit. All
phase events retained, no hidden rate or tap reduction. Each tap has
two fixed 128-float rings (raw and correction). Event deposition uses
257 aligned 48-sample table rows and contiguous AVX2 interpolation, split
only at ring wrap. No heap allocation in tick, but 768 taps would cost
~786 KB of raw/correction state plus response table; bench allocation
outside timed blocks. Integer-sample deposition convention tested in
isolation; root solver fails closed for exact endpoints/tangencies it
does not support. Need real note resets and state/lifecycle proof
before integration. This is not a universal crossing-count guarantee.

Reproducible GCC C++17 -O3 -mavx2 -ffp-contract=off, 400k random deposits
maximum ~1.1921e-7, aggregate relative -170.215 dB vs scalar deposition.
C++ streaming ring compiled; 144 coherent test rows (36 × 1/2/4/8 cubic
Hermite subintervals), all exact reference event counts. Pure bisection
and safeguarded Newton with a monotonic sign-bracket certificate within
2^-26 subinterval units (or 25 fallback bisections); newton/bisection
overall max sample difference 2.3842e-7 relative -155.46 dB. At 48k
1759Hz ratio4 beta1.2, worst reference-relative errors -27.96/-52.90/
-76.11/-98.76 dB for factors1/2/4/8 after the prior analytic smooth-term
correction. These are relative waveform errors, not alias dBc. The
solver directly deposits all supported periodic crossings, including
backward and net-zero crossings; no blanket omission. Actual C++ output
is technical test data, not production audio.

## Remove the analytic correction oracle

A symmetric 49-tap zero-phase FIR from the original continuous,
piecewise-linear step's derivative: simple sampled and least-squares
fit across 0..Nyquist, exact DC sum. Fit maximum response error
2.278e-6 overall, 3.772e-7 over 0..0.2 normalized cycles/sample; sampled
7.170e-6/9.622e-7. Both direct convolutions of the shared smooth sine
term, not an analytic frequency response used to reconstruct output.
Fit deviation from oracle worst -113.43 dB relative, worst factor8
reference -99.24 dB on 36 cases. Unobserved intersample modulation
or non-sine phase sources not covered. FIR can live at note oscillator
level if shared modulator/amount proved, but gain automation, phase
reset, filter/other path alignment need explicit handling. Smooth.h
implements delayed 49-tap FIR at each synthetic stack, not actual plugin.

## Full16 source-only vector gate and budget

Use SIMD across all 16 independent tap phases to identify only candidate
cubic intervals (same monotonicity test, all remaining intervals run
original solver); no omitted events. 320,000 random full16 stack tests
738,920 events, entire scalar/vectorgate ring memory and output exactly
equal, zero mismatches. 24 notes x2 full16 stacks, 48 independent
synthetic stacks each with shared pure sine PM; carrier base 443–779Hz,
positive detune, ratio2/4 beta .15/.6/1.2, four mirrored 100-block
passes per mode, 48k128/96k256; source only, no note/VCA/filter/FX,
real callback/DAW or phase/amount automation. Shared solver samples
analytic modulator subintervals, not whole-rate oscillator oversampling.
Actual packed-deposit bisection baseline benchmark uses 128 frames at
both rates (not same budget); gate-bench/mul use correct 128/256.

Actual vector gate using exact binary multiply by 1/factor in declared
normal positive rates, same-binary scalar vs vector: 48k ratio2 beta.15
mean 1.761->.983 ms, vector p99.9 1.472,0/400 misses; beta.6 2.688->1.536,
1.934,0; beta1.2 3.190->2.051,3.120,1. Ratio4 beta1.2 5.449->3.533,
5.435,400. 96k ratio2 beta.15 3.155->1.629,1.888,0; beta.6
4.658->2.429,13.252,7; ratio4 beta1.2 8.641->5.035,27.351,400.
Deadline 2.66667 ms for both. Local scheduling variation, no cause proven.
Even low/medium cases leave insufficient headroom for real note DSP.

Adaptive 1..8 subinterval factor based on illustrative Hermite phase
error bound abs(beta)*(2*pi*modHz/(hostRate*factor))^4/384 <=1e-6 cycles,
cap8, no general event-count/near-tangent guarantee. Same exact smooth
FIR included in synthetic fixed max factor vs selective per-note factor.
All12 scenario aggregate event counts identical, not proof of equal
times or sound. At 48k beta.6 ratio2 fixed->adaptive mean1.698->1.616,
p99.9 9.394->6.991,5->4 misses; ratio4 beta.6 2.755->2.528,
13.704->9.178,165->11; ratio4 beta1.2 3.632->3.567 all400 missed.
96k ratio2 beta.6 2.318->2.310,13.162->3.546,9->5; ratio4 beta1.2
4.256->4.171,10.311->6.436 all400 misses. Low depth still may miss due
variation. Not sufficient full-source budget; do not adopt as current
production algorithm. Broader FM and nonlinear quality gap unresolved.

Archive source/CSVs only; no generated raw float fixtures or binaries
necessary. Stream ring idea is viable only as further controlled research
after full real processor quality/callback validation and latency/state
architecture. No ship/quality claims, no native run while active.

## Moving detuned stacks and uncertainty in intersample derivatives

`moving_detune.py` evaluates five mathematical 16-tap stacks, independent
carrier rates ±1.4%, shared sinusoidal PM amount and per-tap drift,
fixed stereo weights, six powers-of-two subinterval factors 1..32.
All tap event counts agree; 16x/32x relative convergence <= -178.10 dB
(same solver, not ground truth). At 48k/881Hz with 701Hz motion,
factor1/2/4/8 relative errors -83.92/-106.16/-130.83/-155.87 dB;
96k/881Hz/701Hz factor1/2 -104.01/-128.81; 48k/443Hz/701Hz
factor1/2 -102.60/-125.81. These use known analytic derivatives.

`sampled_motion.py` evaluates four of these stacks using observed float
host modulator samples rather than known intersample derivatives, wider
centered finite differences (1..3 future samples) versus linear and
known-derivative cubic cases, compared with same solver at 32x.
All four 4-point and 6-point cubic cases match all 16 reference tap
event counts; 2-point fails 3 tap counts at 48k/881Hz/701Hz (six total
absolute differences), linear fails in all four cases (28/160/166/32
missing events). Relative waveform error for linear/2point/4point/6point:
48k443Hz701Hz -35.89/-72.98/-101.87/-102.60 dB;
48k881Hz17Hz -26.18/-62.35/-85.59/-86.36 dB;
48k881Hz701Hz -25.82/-59.19/-82.72/-83.90 dB;
96k881Hz701Hz -35.49/-77.29/-103.74/-103.88 dB.
Known-derivative factor1 results -102.60/-86.37/-83.92/-104.01 dB.
Event counts alone do not prove event timing, matching signal or correctness
for sampled arbitrary modulation. No derivative or continuous-bandwidth
guarantee at arbitrary parameters, resets, host automation or external
sample input. This is non-realtime mathematical test output, not alias dBc,
actual plugin output, actual callback budget, listening or release evidence.
No source integration or new CI job.
