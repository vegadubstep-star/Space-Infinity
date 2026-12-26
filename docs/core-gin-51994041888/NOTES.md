# Actual standalone Gin-derived Windows research, 26 December 2026
Commit 9db015824838ad1f32747b4e87adca34d71d2404, run 51994041888,
job 160758664172. Native Windows 2022 AMD EPYC 7763 Family 25 Model 1
Stepping 1, 2 cores/4 logical. Job succeeded; production and experimental
jobs skipped. Artifact 17929554234 downloaded independently: 44,530,372
bytes, SHA256 b2da08209e996e9ad24deb1bab804410a2c2dcc997ae4c2a95ac404f94ec9030,
all 26 ZIP CRCs passed. Independent verify_gin.py rerun succeeded.
96 rows, 75,936 raw timing traces, 16 actual raw float32 SHA and length,
24 exact reblocks, 103,677,952 output components, 6,562,949,904 source
evaluations, direct 15,972 exact additive table samples, 1,056,000 exact
scalar/time-vector interpolation reads and 2,160 detune/pan checks.
Both single-tap and eight independent taps *per oscillator* are full 4x.
Exact new scalar vs new vector PCM/explicit numerical state per callback,
full lifecycle 32 note on/off/retired, 24 active >=16 released, final
silence, zero tracked allocation/deletion. This is the new source
relative to itself, **not** parity with original production oscillators.
Single-tap full mean median gain 33.48% (30.59–37.98%);
eight-tap full mean median gain 26.83% (24.38–29.70%).
Single full misses scalar/vector 7452/6062 of 7452; all callbacks 11782/7839
of 18984. Eight full misses 7452/7452 of 7452; all 12664/11415 of 18984.
Eight at 96k128 full mean/p99.9 4.065/4.7149ms (one-pole), 4.4883/5.0236ms
(cascaded SVF), deadline 1.3333ms, all 1272 misses each. At 96k256
6.1877/7.2543 and 7.0951/10.3159ms, deadline 2.6667ms, all 634 each.
No realtime qualification even with eight new taps. No actual production
plugin, host decimation, legacy state, FX, install or DAW test. All
original factory/preset/legacy routes unchanged. No release or user ZIP.
