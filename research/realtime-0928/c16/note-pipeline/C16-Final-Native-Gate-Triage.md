# Candidate 16 native diagnostic decision — 22 December 2026
**HOLD release.** Run 51156903279, commit c86ae848eb47001f7ca472c9a965badd4e9ee7d0. Both evidence archives independently downloaded, extracted and SHA256 matched Actions artifact digests. Windows job 157991717742 diagnostic success; macOS job 157991717999 experimental ARM kernel parity gate failure. No new workflow launched. The diagnostic success is NOT an acceptance pass.

| Metric | Windows | Apple Silicon |
|---|---:|---:|
| Targeted cases | 287 | 287 |
| Candidate cases failing timing | 136 | 175 |
| Deadline misses, before → after | 39202 → 39834 | 18103 → 28672 |
| Paired sequential median p99 gain | −0.73% | −72.65% |
| 32-case ABBA misses, before → after | 13141 → 13055 | 7759 → 9178 |
| ABBA median p99 gain | +8.78% | −61.81% |
| ABBA median p99.9 gain | +6.69% | −53.81% |
| 48k128 paced one instance compute misses/1800 | 1052 → 1126 | 44 → 751 |
| 48k128 six-second overlap saw p99 ms | 3.838 → 3.927 | 4.679 → 4.880 |
| 48k128 six-second overlap table p99 ms | 5.684 → 6.350 | 8.924 → 9.377 |
| Native regression | 109/109 | 111/111 |
| Default PCM pair equality | 54/54 | 54/54 |
| Factory safety / unchanged input hashes | 119/119 | 119/119 |
| Factory channel PCM hashes exact vs prior candidate | 1122/1122 | 1122/1122 |
| Factory regions with timing misses (of 561) | 5 (10 misses) | 90 (485 misses) |

48k128 deadline is 2.667 ms. Six-second overlaps retain 24 active notes (16 released), and full 16 taps on each oscillator at existing 4x. On Apple Silicon even paired short full overlap p99 saw 3.118→4.256 ms, table 5.901→10.117 ms. Variation is substantial on hosted runners; ABBA reduces but does not remove scheduling/clocks confounds. Zero tracked operator new/delete in targeted callback cases is evidence against those allocations, not proof of absence of every blocking operation. Exact PCM verifies unchanged sound on compared render fixtures, **not proof of warmth/click repair**. Both native sample event sets are identical default path; event-window analysis is descriptive, not an audition or automatic click classification.

## Experimental note-pipeline decision
All modes maintained exact sample and coverage parity in native note-pipeline captures. Windows memo-only 8/8, median p99 −0.46%, p99.9 −2.23%; filter-bank only 8/8, p99 +2.60%, p99.9 +0.05%, max −7.68%; combined 8/8, p99 +2.65%, p99.9 +0.60%, max +0.81%. Neither meaningfully resolves misses. macOS memo-only 8/8: p99 +4.28%, p99.9 +6.46%, max −3.75% with worst p99 −35.14%; no general promotion. Experimental ARM modes 3/4/5 fail 33 deterministic checks despite tiny numerical errors; do not change tolerance or enable by default. No quality reduction or mode promotion.
 
## Next measured action
Remove C16 diagnostic/default-path overhead via compile-time isolation of the experimental note pipeline; compare actual C15 or macOS C14 default path against isolated mode zero with paired ABBA, identical inputs, counts and 4x. In particular inspect C16 filter memo/frame construction and branches in the hot note path and x64 array/lambda restructuring. Compiler register pressure/code layout is a hypothesis, not a demonstrated root cause. Avoid spending another full runner cycle on an unmeasured kernel-only gain. Use same-binary mode A/B plus independently built default code to distinguish dispatch/layout from workload. Preserve the earlier validated factory inputs and saved IDs. High-pitch sample seam and phase-only tonal studies are separate controlled research, not candidate changes; native validation/audition still needed. The draft hosted VST3 and sample stress fixtures have not been compiled or executed natively.

Archive provenance:
- Windows artifact 17594841015, SHA256 04102c776f3441c8ac1015cf4a2064a6b476b194371b0417dea57ed561914435.
- macOS artifact 17593613514, SHA256 b57ca4a55195431ecd371a4e52c77095f53cd2c6d2b606ae95ca15ef2abc3ee7.
- Raw extracted summaries accompany this report. Official DAW playback/subjective listening not performed; no installer ZIP authorized.
