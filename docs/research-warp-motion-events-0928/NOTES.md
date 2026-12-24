# Standalone event-local slope-weight research, not integrated

At a wrap, the plain piecewise warped saw has value jump -2 and derivative
jump (A-B)*phaseStep. At the monotonic internal breakpoint, derivative jump
(B-A)*(phaseStep-splitSpeed) for forward crossing; absolute relative speed
handles a predicted reversed crossing. The frozen model fixes slope weight
at the present sample, although contributing events occur earlier/later
within kernel support. This experiment predicts local-linear event times
for every periodic contributing event, evaluates slope difference at
linearly extrapolated/clamped amount at event, and compares to the prior
frozen and local-relative-speed approximations. A fourth oracle-like variant
uses known sinusoidal amount at the same predicted event time (still
approximate event times; not an implementable arbitrary future solution).
Exact sinusoidal analytic residual reference at 32x/64x to the same
windowed-sinc target, excluding saw quadrature error, from prior script.

24 cases 48k, 443/881/1759Hz, 1/17/101/701Hz amount modulation. 32x/64x
reference relative differences -109.16dB or below. Mirror 881Hz at
17/101/701Hz frozen -113.07/-99.85/-83.21dB relative RMS, local event
weight -116.14/-108.09/-90.89dB. PWM 881Hz 17/101Hz frozen -81.86/-66.93,
relative speed -102.65/-86.00, event weight -109.53/-89.45. At 701Hz
PWM 881Hz frozen -55.88, relative -62.14, event weight -60.99 (regression);
1759Hz PWM701 frozen -49.56, relative -57.02, event weight -54.89.
443Hz PWM701 predicted nonpositive relative speed on 15,859 of 48k samples.
No general high modulation fix; event time prediction/curvature unresolved.
The model excludes the repository's actual clean extra triangle smoothing,
note-level effects, arbitrary automation, listening, actual callback cost.
Do not promote or claim alias dBc. Further investigation after real
packed-lookup result: true bounded moving-breakpoint solver / higher-rate
source isolation with explicit latency/state and transition handling.
No new commit/job for this model.
