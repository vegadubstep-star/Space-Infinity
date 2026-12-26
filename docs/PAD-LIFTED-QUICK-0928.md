# Owned note per-age downstream lifting — scoped 4x native qualification
Research only. No production source changes, release installer, or new quality mode.
The preceding intended sparse specialization correction accidentally omitted all eight
workflow routing markers in its commit message. Run 51939592209 therefore executed
ordinary QA, not the intended pad candidate. At observation, native compile, isolated
oscillator gate and bounded positive stack benchmark had passed; the real DSP rate
comparison was still running. Do not interpret its results as qualification of 7423.
Do not overlap that workflow. The next actual push MUST contain all eight prior
markers plus [qa-pad-lifted], and verify the lease, branch and completed runs.

This candidate keeps the corrected 7423 exact sparse path and adds separate 23807
(7423 + 16384), **not** 15615 approximate held-scan preblend. It uses the actual
original owned step through both independent 16-tap stacks, mixer, sub/foundation,
noise and current envelope/controls. It stops just before preFilter, captures the
actual current-age M/S accumulators (including original oscillator B arithmetic),
sub/bypass/foundation, cutoff/coefficient/resonance, residual local drive, VCA level
and centre weight, and runs the following exact original-rate passes:

- pre-signature L/R pure shaping on AVX2 ages, with chronological per-channel DC
  recurrence, preserving all four original pre-DC lanes and original M/S roundtrip;
- original character warmth, original refined input drive (original libm tanh,
  exact chronological coefficient tape, no rational approximation beyond the
  existing floatTanh warmth implementation); exact legacy drive when selected;
- original mode0 onepole M/S, resonance, secondary filter, DC, residual local drive,
  filter power, body/sub/foundation and actual per-age VCA;
- independent colour and voltage colour histories, chronological memory and DC;
  pure shaping across ages, original blend/voltage roundings;
- original owned post circuit and centre weighting, then separately lifted
  postDc signature recurrence in the actual post bank, and original stereo and
  age-limited declick/old processed tail finish.

No oversampling, tap, tail, filter, FX, state, or latency change. The shared controls
are immutable in a preallocated, private published tile. Original narrow 4x
specialized guard (clean shared/manual16x2 AVX2 poly synth mode0, no PM/FM 1/4,
exact sparse route preserved, MIDI/retire/tail/pressure guards) remains. Source and
downstream state are independent under that predicate: source phase/amp/modulation
and filter coefficient updates never read downstream history, apart from early
retirement (guarded; fallback restarts the complete private note). Cancellation
checked between phases/ages; incomplete worker is not committed, caller computes
from canonical state using prior exact ownership/ordered sum. Additional age and
scratch storage only in derived lifted tile, static bound within original 8MiB
slot; no new RT alloc/lock/wait, but actual Windows cancellation/host/multi-instance
and performance remain unproven.

Local real downstream differential test uses original current headers and
original scalar formula, continuous state across 72 synthetic scenarios (3 internal
rates 176.4/192/384 x 24 scenarios, moving/held/disabled signature/character/drive,
stereo/mono, refined and legacy, changing secondary modes, filter match, independent
voltage colour, residual drive and onset). 24 independently seeded notes, 24
chronological blocks of varied lengths 1..256. 7,014,552 ages, 14,029,104 exact
bitwise float output components, 14,029,104 exact bitwise double power components,
41,472 exact numerical complete downstream state checks, including deliberately
nonzero upper preSignature DC lanes. Local GCC isolated split TU baseline compiled
without AVX2 and lifted TU with AVX2, exact; mirrored interleaved stage-only times
1290.14 -> 970.185ms (~24.8% aggregate). Both TUs AVX2 1111.13 -> 800.924ms
(~27.9%). Timing excludes fixture/tape setup and full source/control/render/FX;
not whole-callback or Windows evidence, not a release gate. Original local
character/colour fixtures and actual captured 514536 note data archived separately.
No repeated capture.

Native workflow: all inherited injections including corrected sparse path, then this
one. Standalone MSVC exact extracted-stage differential before actual processor
stress. Same-binary 3327/7423/23807/23807/7423/3327 on the same six factory inputs,
separate count7423 + count23807. All exact prior3327 raw float SHA/PCM/input and
phase-control identities required, same mode repeat, strict original route count,
full positive specialized and sparse coverage, positive lifted tile/note/age count
in every case, zero restart and tracked RT allocation/deletion. Actual CPU misses,
p50/p95/p99/p99.9/max/deadline slack and caller/process/worker CPU, actual count
coverage. This only detects strong candidates/regressions; 3.2s truncated tails
and not full note-count, 119 factory or installer/state/rollback/DAW tests. Do not
ship if any CPU deadline misses, weak route coverage, audio mismatch, or absent
beta/release qualification. Native build and actual coverage are not yet established.
