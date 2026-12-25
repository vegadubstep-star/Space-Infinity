# Reprofile current V actual architecture — clocks only

Explicit [qa-warp-pending-drain] plus [qa-warp-v-stage] selects only
this research. Exact viewed V injected source, no production source or DSP
expression changes; new profile injection after real count instrumentation.
Use original 6s held46, moving44, local amp/noise53 and pitch/drive54 at both
48k128 and 96k256, no reduction in 16x2 or 24 active/16 released workload,
2111 full-no-MIDI callbacks each. Six mirrored mode0/3/4/4/3/0 passes
(108000 timed), each exact PCM against actual prior V, independent count
pass per rate (18000 callbacks) matches all respective actual V native and
pitch counts, no allocation/delete. Mode0 does not read clocks but contains
instrumentation branches. Mode3 samples one internal frame in sixteen,
rotating offset each callback; full host/render, note global and source
clock hierarchy. Distinguish noise generation, noise age, filter coefficient
and onset age, filter, gain/drive age, local drive and post VCA, deferred
post, host chunk setup/render/after. Mode4 additionally clocks aggregate
prepare/tick/output and actual event deposition. Native route proof sampled
explicit V direct calls, both 16-lane stacks and actual event counts. Raw
clock and callback traces matched exactly, full cohort medians, raw cycles,
p50/p95/p99/p99.9/max/slack/misses. Different instrumentation costs, nested
nonadditive clocks; no extrapolation as exact CPU, scheduler claims or
release timing. This targeted four-case profiling subset is not a replacement
for the ordinary full regression or any release gate. No production or
sound change, no package. Local exact patch anchors and Python syntax tested,
MSVC compile and actual results unknown.
