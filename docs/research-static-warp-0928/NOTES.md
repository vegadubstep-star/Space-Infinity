# Static clean monotonic phase-warp edge experiment — source-only, not integrated

The earlier actual 252-render diagnostic showed severe native-rate clean saw
mirror/PWM nonharmonic and upper-band gaps, but no subjective or moving-warp
proof. This standalone C++ experiment tests a mathematically distinct repair
for **only plain clean saw, stationary mirror and PWM** using the exact
existing clean StepTable and its reverse-integrated slope residual. It is
not the existing processor wavetable warp path, not a new plugin build and
not a comparison to the actual 96k host reference.

A monotonic piecewise-linear phase map has a value step of -2 at wrap and
two opposing slope jumps, one at the wrap and one at the internal
breakpoint. At constant positive pitch/warp, existing periodic BLEP plus
periodic integrated residual (BLAMP) correct all events, including overlap.
No global EQ, no phase or gain modifications, no choice to evade overlap.
Correction is symmetric and evaluates all periodic edges analytically.
The desired spectrum is the exact Fourier integral for the piecewise
linear saw, with the original clean sinc + quarter-host-sample triangle
shaping. Analytic ideal and shaped reference are distinct.

252 coherent cases: 3 rates, 6 pitches, 2 modes, 7 amounts. Actual standalone
float corrected worst nonharmonic -117.75 dBc mirror / -107.95 PWM, minimum
improvement vs **unfiltered mathematical waveform** 110.11 / 103.44 dB.
Max in-band magnitude deviation from analytically shaped reference
0.000108 dB, phase error <=2.79e-6 rad. For 48k/881Hz amount .75,
mirror naive -17.13 -> -129.05 dBc; PWM -14.73 -> -126.61 dBc.
Naive is NOT current plugin: the actual plugin reads legacy waveform mips.
Coincident folds are not separately counted. No actual processor, CPU,
tone preference, FM, scanned shape37, nonlinear, moving warp or compatibility
evidence. A moving breakpoint is not stationary: correction using frozen
warp amount can be inaccurate. Need explicit time-varying crossing/slope
model, moving reference, full taps and real callbacks before any integration.
No production code or active native workflow touched; production stays 4x.
Reproduce: g++ -O3 -std=c++17 -ffp-contract=off static-warp.cpp -o static-warp;
./static-warp; OPENBLAS_NUM_THREADS=1 python analyze.py. Binary float
diagnostic intermediate intentionally not retained; metrics and source
retained. No musical render.

## Moving-source numerical probe

24 48k cases: 443/881/1759Hz oscillator, warp amount .5+.44*sin at
1/17/101/701Hz. Compared naive versus frozen stationary correction and
approximate relative crossing-speed correction for PWM against a 32x
oversampled mathematical waveform, filtered using the original clean
impulse and decimated. Raw 32x sampling reference showed substantial
nonconvergence: 128x reference reduced measured error ~12dB at 1Hz, so do
not use the raw reference as exact. Additional reference corrects the
constant value step with a high-rate PolyBLEP before decimation; finite
reference shaping remains (not ground truth). At 881Hz 17Hz PWM frozen
error -80.66dB, local speed -86.07dB; at 701Hz frozen -56.02, local
-62.46dB. Mirror 881Hz 17Hz -87.48dB, 701Hz -81.74. All relative
waveform RMS error, **not nonharmonic alias dBc**. This confirms
moving warp needs separate validation, fast moving PWM not exact under
frozen or local-speed model; crossing speed can reverse (443Hz / 701Hz).
No adoption: require exact treatment or separately validated high-rate
route, actual processor comparison with prior 4x, click/automation,
full 16x2 polyphony and timings. The local model deliberately makes no
claim for FM or scanned harmonic families. No music or audible renders.
