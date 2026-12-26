# Real full-rate compact window and custom source ownership research

Actual prior source packet run 51913062571 shows no callback gain and all
four active 2x source routes fail the conservative source screen. Reject that
route; still use the original 4x source, filter, envelope, nonlinear path,
gain, phases, tails and FX. No extra latency, no new quality control, no
load-dependent rate change. Prior exact owned renderer excluded custom shape
30, so Afterimage Vault remains by far the worst full-overlap case (16.43 ms
vs 5.33 ms on the latest same-run reference). Enable safe immutable custom
source sharing first, rather than repeat a known failing lower-rate route.

Mode255 unchanged wide/reference DSP (the experimental mailbox retains the
same latest-value semantics). Mode2303 compact exact fused 256-frame window,
not the source-packet decoder; mode3327 adds custom full-rate source. Existing
1024-frame wide reference remains for longer windows. Directly accumulate
each accepted note's output in original ascending slot/age arithmetic order:
same initial zero, float mid/side operations, double filter powers and last
visual cutoff/resonance. This eliminates the full per-note ordered transpose
and replaces the 1024-frame result/optional-context storage with 256-frame
storage on the actual modulated chunks, without reducing processing length.
Actual latency, worker completion, memory traffic and timing are to be
measured. Private state/cancellation/duplicate complete job unchanged.

Custom raw and clean quality reads restored verbatim from qualified serial
path; both immutable asset pointers refer to the same already-acquired
media front, no per-note copies/FFT. On published wide custom job, one
audio-thread atomic pin is acquired before job readiness. Old front can
continue to be published/replaced; non-audio publisher retires a pinned
snapshot into its own list and destroys it only after the final release.
Caller releases a previous pin only once all ready/running/cancelled jobs
have ceased reading; each slot's pin is also released after worker join and
before mailbox destruction (member order). Caller-only fallback uses the
ordinary current front synchronously. The smaller independent pool retains
the existing guard against custom media. No change to actual project/table
data or publication order. No audio shared_ptr ownership changes, allocation,
reclamation, wait or lock. Existing worker notification remains research,
not a production/thread-host guarantee. Non-audio retirement vector may
allocate; reclamation is on later publish or teardown. At most one pin
per live wide pool slot, no automatic destructor on audio-side payload.
ReleaseResources/host lifetimes and concurrent actual UI edits are not yet
plugin-validated.

Actual scoped Windows test: 2303 attribution first, then 255/3327/3327/255
same binary, separate count3327. Same six real factory stress configurations
as prior with 3.2s truncated duration, exact prior raw host float/PCM and
phase/control fingerprint + input identities, retained full 16x2 geometry
and 24 incl 16 releases, native caller/worker allocation probe, actual
positive full compact coverage, custom owned and published pins specifically
for Afterimage Vault, route counts original. Process, caller and worker
CPU and actual wall p50..p99.9/max/misses. This is only quick elimination,
not a complete sustained/release/installer/DAW pad beta gate. Do not ship
based on local stress or a successful compile. Production is still original 4x.

Local standalone actual GCC native pool+mailbox concurrency, 200000 writer
publications, 18000 caller epochs x24 note jobs=432000 exact accepted results,
deliberate delayed worker reads after cancellation, final generation correct,
all 200001 snapshots destroyed after off-audio teardown. 9021 publication
pins, 3596 duplicate/cancelled, 8979 serial pool fallback, 10106 reads after
cancel, tracked regular global new/delete zero on caller/worker. ASan+UBSan
separate run (LeakSanitizer disabled) also exact, 17266 pins, 12815 cancelled
and duplicates, 734 pool fallback, 42066 reads after cancel. 51200 ordered
frame sums compared exactly across 24 synthetic note results. Synthetic
pool/publisher fixture only, not actual concurrent processor media/host or
proof of efficiency. Fallback rates intentionally high under forced stalls.
Reproduce in scripts/research-pad-pinned-0928 with GCC -std=c++17 -O3 -g
-mavx2 -ffp-contract=off -pthread pin_test.cpp PadWidePlatform0928.cpp.

Scoped CI additionally builds and executes the same forced-cancellation,
publisher-lifetime and ordered-sum stress with the native MSVC/Windows
address-notification bridge, with assertions retained even in Release
configuration. Actual processor quick test follows only if this passes.
