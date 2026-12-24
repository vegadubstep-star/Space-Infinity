# Fixed-weight cohort event deposition (source-only technical research)
Separate independent original mathematical PM test; no actual plugin,
musical output, listening or release claim. Prior per-tap ring does
2 x 128 floats per tap (8192 bytes per full16 stack). When all tap
weights are fixed over every correction's support, linearity permits
the weighted mid and side correction sums to be deposited into two
cohort rings, and raw weighted sums into two delayed raw rings
(2048 bytes per full16 stack). Preserve every event, phase, stereo
weight and sign. Width external to stack only if explicit latency/state
and ordering prove equivalence. Time-varying individual tap weights,
voice steals, note reset, changing gain/width, warp amount or arbitrary
modulation require separate proof; no reuse through unproved changes.
Output floats differ by accumulation order. Correctness is not bit exact.
Fixed 26 sample latency remains, as does same event solver and smooth
term FIR. No deliberate high frequency, note or tap cuts.

GCC14.2 -O3 -mavx2 -ffp-contract=off, local AMD EPYC 9V74.
1,280,000 randomized full16 samples, 2,956,336 events and all carrier
phases exactly equal to per-tap ring. Mid/side max abs 5.36442e-7 /
3.50177e-7, relative -135.10/-135.53 dB. No unsupported boundary
or overflow in benchmark. Same adaptive factors, shared analytic
sine PM and 49-tap FIR on each stack in both timed modes; full24x2x16
synthetic stacks, host48k128 and96k256, mirrored 4 x100 blocks.
All 12 case event counts exact. Source-only, not processor callback cost.
48k ratio2 beta.15 mean1.0803->.9226ms p99.9 1.8497->1.0366, 0 misses;
ratio2 beta.6 1.6045->1.4555 p99.9 4.6189->2.4021,2->1 misses;
ratio4 beta.6 2.6295->2.4964 p99.9 4.9443->3.5083,72->13 misses.
96k ratio2 beta.15 1.8448->1.5142 p99.9 3.1039->3.6609,4->1 misses;
ratio2 beta1.2 2.8287->2.5962 p99.9 3.3337->4.9674,400->37 misses.
Ratio4 beta1.2 all400 missed at both rates, mean48k3.7498->3.6349,
96k4.343->4.1023. No scheduler cause proven; some tail regressions.
Not adequate for actual worst-case CPU budget or arbitrary PM. No
adoption in production, no actual processor implementation yet.
