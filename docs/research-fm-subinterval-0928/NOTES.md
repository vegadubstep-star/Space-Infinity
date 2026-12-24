# Subdividing sine PM crossings only (standalone mathematical research)
36 coherent host-rate cases as prior archived docs/research-fm-event-0928.
Cubic Hermite between analytically known sine modulator positions and
derivatives, 1/2/4/8 subintervals per host sample; output and actual clean
StepTable deposition remain at host rate, not oversampling the processor,
not changing cutoff/quality. Every polynomial derivative extremum split.
144 rows, every case/factor event count equals exact sinusoidal roots.
Counts alone don't prove root times. Worst reference-relative RMS for
1/2/4/8: -27.96/-52.90/-76.11/-98.76dB, all at 48k1759Hz ratio4 beta1.2;
exact crossing oracle there -105.21dB (limited spectral reference).
48k881Hz ratio4 beta1.2 -53.13/-76.39/-99.82/-109.79dB.
48k881 ratio2 beta.6 -96.47/-117.91/-121.27/-121.29dB.
The latter ratio/depth is relevant to the existing stationary saw with
sine phase modulator, not actual plugin output or arbitrary modulator.

A simple illustrative Hermite error upper bound for exact sine phase,
abs(q-H) <= abs(beta)*(2*pi*modulationHz/(rate*subintervals))^4/384.
Choosing next power of two 1..8 to target 1e-6 cycles (cap8) on this
grid uses 12/12/9/3 cases at factors1/2/4/8 and worst relative -98.76dB.
This is not an event-count or root-time guarantee near reversals, nor a
global quality guarantee: must fail closed outside proven bounds. Exact
smooth sine response is analytically restored in this test (not available
for arbitrary moving FM). Offline scatter, fixed future support/latency
needed; no native implementation or CPU evidence. A streaming event
architecture must bound events, preserve phase-continuity, handle
modulator shape/gain/detune transitions, align all routes/filters and
compare actual full unison cost. Cannot adopt based on these rows.
