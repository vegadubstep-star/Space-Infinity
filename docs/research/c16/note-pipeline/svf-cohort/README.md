# Exact SVF reciprocal cohort — rejected isolated experiment
Original C15 PreparedAnalogueSvf::prepare caches g/damping/reciprocal per
note; C16 FilterFrameMemo addresses the cutoff/angle calculations, not the
following reciprocal. This test compares the actual original prepare
against an adjacent exact memo that copies the *coefficient cache only*
when g and damping exactly match. No copying integrator histories, no
changes to sound, unison count, oversampling, or release. Randomized
parity over 100,000 internal frames, partial masks, mode/cascade and
reset: 2,878,858 coefficient state updates, 1,087,021 copies, exact.
Actual local GCC -O3 -ffp-contract=off, 8/24 notes, first stage and
cascade, five held/moving/clustered/scattered/step topologies; 3 ABBA
repeats, 100 blocks of 512 internal frames per leg. Median percentage
improvement positive = faster. Results:
| Topology | mean | p99 | max |
|---|---:|---:|---:|
| held | -1.55 | -22.37 | -11.82 |
| shared sweep | -8.27 | +15.92 | +4.72 |
| clusters | -10.96 | -19.79 | -12.68 |
| scattered | -7.73 | -19.06 | -12.99 |
| steps | -3.81 | -49.97 | +0.27 |

For shared sweep/cluster, 8 notes mean -0.42%, p99 +15.97%, max +10.77%;
24 notes -12.61%, -28.90%, -19.49%. No consistent gain; copying
coefficient structures and extra branches costs more than the warm
cached divider. Do not integrate or launch native tests solely for this
unpromising approach. Native end-to-end C16 note filter SIMD test
remains active independently. Local component-only benchmark, not
callback performance or proof of quality. Benchmark CSV, source and log
included for reproducibility. Use original engine header from C15
native-vst3/Source/AnalogueCircuit.h (e.g. g++ -std=c++17 -O3
-ffp-contract=off -I native-vst3/Source SvfFrameMemoProbe.cpp -o probe).
