# Sine-PM saw crossing reconstruction (standalone research)
2026-12-24, not production or native processor code. Current Windows research run
51657254317 is independent. These are mathematical isolated oscillator error
measurements, not a listening test or measured callback CPU.

36 coherent cases, 48/96 kHz, 443/881/1759 Hz, modulation frequency ratios
2/4, phase depth 0.15/0.6/1.2 cycles. Actual float clean StepTable exported
by table.cpp from the normalized source header. The reference analytically
splits the true sine-modulated phase at its monotonic turning points, finds
all integer crossings, computes Fourier coefficients from the signed jumps
and smooth analytic sine derivative, and applies the frequency response of
the exact piecewise-linear step-table interpolant. Fourier sum truncated at
8x host sample rate: not an ideal brickwall or proof of convergence, but
comparison against oracle-like exact crossing deposition has worst relative
RMS residual -105.21 dB over this grid. Both this and candidate receive
the exact analytical smooth sine response, which is unavailable for arbitrary
plugin modulation. Result does not prove full antialiasing of modulated
harmonic families or actual production FM. Offline circular scatter only;
a possible streaming equivalent needs fixed support/lookahead latency,
state, phase-unwrapping/reversal and event buffer overflow handling.

144 data rows. Net endpoint linear interpolation missed 8,790 events over
five cases, and 2-point derivative cubic reconstruction missed 2,240 in one.
Cubic Hermite with actual analytic derivatives or four-point numerical
derivatives captured all event counts across the grid, including 4,395
net-zero double-crossing intervals each. Event counts do not prove exact
event times. Worst relative error over all cases: linear -1.93 dB, analytic
cubic -27.96 dB, 2-point cubic -7.37 dB, 4-point cubic -19.97 dB. At 48k,
881 Hz, ratio4, beta.6 cycles: linear -25.98 dB, analytic cubic -74.63,
4-point -70.38; beta1.2: -4.75/-53.13/-50.59, linear loses 1,310 crossings.
At 96k1759 ratio4 beta1.2 analytic/4-point -53.20/-50.67 dB. A general
solution cannot merely inspect net integer changes or assume one event
per interval. High-frequency deep FM needs robust root-time reconstruction
or validated higher-rate processing. No integration, no claimed CPU
improvement or new native job; production remains 4x.
