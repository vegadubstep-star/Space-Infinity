# Independent exact 4x note blocks — local architecture research, not a plugin build

The real Windows factory-pad mode7 remains far over deadline. Per-note
independent chronological blocks are a different dataflow, not a hidden
decrease in oversampling, polyphony, taps, release, or effects. This prototype
uses original physical wave7, positive saw and synthetic custom30, original
4x onepole/SVF/cascade, Signature oscillator/pre/resonance/post, MusicalDrive,
colour pair, 4x sub/noise and precomputed synthetic chronological controls.
Local FFT shim, not full JUCE. 24 independently seeded voices enter at staggered
times; .65-second render, no complete long tail, not actual factory/DAW audio
or Windows. GCC 14.2 AVX2, 9 allowed logical CPUs in local sandbox.

The serial original sample-major reference and independent note blocks consume
the same exact control/phase/envelope inputs. Each job receives immutable
input state and frame data and writes only a private result. One caller claims
unclaimed jobs, then consumes ready worker results or computes the exact
duplicate immediately if a worker has not finished. The callback never waits
or blocks on a worker, and no late result may mutate canonical note state.
Three preallocated pools are reused only after all claims are complete or
cancelled. State and per-frame stereo sums commit in original ascending note
order. There are no added output frames or lookahead in this prototype.

Initial static mailbox run only establishes same-implementation parity; the
first dynamic attempt diverged because a fixture scan typo used 1Hz instead
of the reference .33Hz (first difference sample19, approximately -25.8dB
relative). Failure evidence retained; corrected dynamic runs require exact
float PCM, final phase and explicit filter/colour/noise state versus unchanged
reference in every ordinary pass. The separate reset/steal stress compares
with serial on deliberately changed input, not normal reference or click proof.

* dynamic.cpp: group of two notes per job, 12 scenarios, 0/3/5/5/3/0 workers;
  72/72 exact, 96k128 moving full mean 4.07568 to 1.166155ms (5 workers),
  614 to 8 misses; 96k256 moving 7.36459 to 2.407ms, 306 to 19. Aggregate
  process CPU rises (e.g. 1456.85 to 2248.535ms at 96k256); not lower total CPU.
* dynamic-one.cpp: one note per job, 0/3/5/7/7/5/3/0, 96/96 exact,
  96k128 motion 3.62746 to 1.031295ms with five workers, 614 to 4 misses;
  96k256 7.791635 to 2.097705ms, 306 to 13. Seven workers sometimes faster
  but worse tails. A separate mailbox stress briefly overlapped this sweep,
  so these timing tails are not a clean comparison.
* cancel.cpp: one note, worker checks cancellation every 32 internal frames.
  The cancellation is solely for redundant speculative copy; the caller
  always renders the complete canonical note. 96/96 exact; 16,464 duplicated
  jobs, 12,430 worker cancellations observed before timing end, zero exhausted
  pools in regular sweep. 96k128 motion 4.13655 to 1.083325ms five workers,
  614 to 27 misses; 96k256 7.84998 to 2.150625ms, 306 to 2.
  Seven-worker 96k256 1.88232ms but one miss. 20ms deliberate stall every
  fourth claim with generation reset: 8/8 exact with serial, 300 exhausted-pool
  fallbacks, 1049 duplicates, 1006 observed cancellations; real-time misses
  remain. Counter excludes workers that cancel after timing ends.
* audit.cpp adds scoped global operator new/delete including aligned forms
  on caller and worker threads, lock-free atomic assertions. It does not
  intercept raw malloc, system/library internal allocation, or prove Windows
  behavior. Timing captures process and caller CPU, not only wall; exactness
  must pass, not just time. See audit CSV.

PinnedMediaMailbox.h is a research adaptation of the actual SPSC three-slot
mailbox, allowing audio to pin immutable assets for a job pool so delayed
workers cannot read reclaimed media. Publisher owns deletion, coalesces if
the back slot is pinned, retries off-callback; no callback allocation, lock,
wait, spin or shared_ptr destruction. Lease ownership is explicit, bounded
and must be released once after all users finish. Stress exercise mailbox.cpp
deliberately delays six workers, 300k reader acquisitions and 200k publication
generations. It is not yet integrated or guaranteed for plugin destruction;
all workers and lease users must be retired on non-audio teardown.

Reproduction after compiling each prototype separately:
```sh
for src in parallel dynamic dynamic-one cancel audit; do
  g++ -std=c++17 -O3 -pthread -mavx2 -ffp-contract=off -I. "$src.cpp" AdjacentTable16.cpp PositiveSaw.cpp PositivePulse.cpp NativeEdgeAvx2.cpp -o "$src"
  ./"$src" > "$src.replay.csv"
done
./cancel stress > cancel-stress.replay.csv
./audit stress > audit-stress.replay.csv
g++ -std=c++17 -O3 -pthread -I. mailbox.cpp -o mailbox
./mailbox
```

## Actual engine integration next, not automatic adoption
The full processor contains per-sample shared control smoothing, MIDI/sample
offset events, note state/retirement/steal, LFO and phase dependencies, note
circuit post-state, global ordered audio summation/declick/level match/FX.
Extract an exact serial note-render segment first, with immutable chronological
frame context and per-generation private state. Segment at MIDI offsets; commit
prior state before each MIDI event and handle retirement, idle phase advance,
ordered sum and visual state. Preserve exact original global stages. Start with
bounded supported synth routes and retain original fallback for unproven paths.
No worker may access changing parameters, mutable media, stack contexts or
canonical state. Asset lease and bounded cancellation/pool retirement are
prerequisites. Then compare actual same-binary four-times processor full pad
workload, with independent process/caller timing, deadline distributions and
multi-instance total CPU; worker parallelism alone is not a CPU efficiency
claim. If the host/platform cannot support this safely it is not a release
solution. Do not spin, block, wait, silently reduce quality or drop releases.
All full release and beta gates remain; no package based on these tests.

## Completed allocation-audited rerun
96/96 ordinary passes exact to both references; 8/8 forced stalled/reset
passes exact to the serial reset reference; zero tracked new/delete on either
thread in all 104 passes. Ordinary 15,440 duplicates, 12,081 observed
cancellations, no exhausted pools; stress 1,061 duplicates, 1,017 cancellations,
263 exhausted-pool fallbacks. In moving 96k128, 0 vs 5 workers full mean
3.86991 vs 1.06275ms, misses614 vs10, worst p99.9/max11.6366 vs1.49187ms,
process CPU1543.38 vs2052.025ms, caller1543.38 vs454.1215ms.
Moving 96k256 7.43392 vs2.047995ms, misses306 vs1, p99.9/max10.6376 vs2.91991ms,
process1478.53 vs2070.33ms, caller1478.53 vs441.501ms. Seven workers mean
1.80514ms but four misses at 96k256 and higher aggregate CPU.
Only 18/48 scenario/worker combinations have zero misses. Not a deadline gate.
Rebuilt mailbox stress after explicit C++17 atomic initialization: OK=1,
300000 reads,58983 worker claims,241016 busy skips,119203 deferred
publications,last_seen200000. Force stalled worker tests do not pass timing
and remain evidence of uninterrupted correctness only, not audio continuity.
