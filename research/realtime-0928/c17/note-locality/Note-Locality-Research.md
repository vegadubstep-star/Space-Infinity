# C17 note-local locality experiment — candidate research, no DSP promotion
22 Dec 2026 UTC. C17 production diagnostic run 51181380336 is in progress. No additional CI or release.

## Measured standalone result

Source header `SignatureVoicing.h`, exact Git blob c72b3cdb552c44d0f38b8958b81a11e04b496b73 verified against C17 be585dbe24f5682df3053c4e16d3aecc3b652519. Local Linux x86-64 virtual CPU reports AMD EPYC 9V74, GCC 14.2.0. Unmodified SignatureVoice::oscillator (A and B, each 16-tap input), preFilter, resonanceBody, postVca; synthesized fixture input, 192 kHz internal rate (=4×48 kHz), 1024 internal samples, held and microdrifting pitch, 8/16/24 independent note states. This is NOT the original oscillator generator, JUCE or host callback. Input construction outside timed region. Compare original sample-major order and note-major tiles of 4/8/16/32/64 internal samples, canonical note-slot sum order retained, same per-note state and all scalar/SSE maths; no workers or quality cuts. Repeated ABBA 5× per case (80 blocks per arm), 150 paired rows. Exact output bit equality in all 150 rows and seven additional sequential blocks per case before timing. No native platform claims. Rebuild:

    g++ -std=c++20 -O3 -fno-fast-math -ffp-contract=off -march=x86-64 -Wall -Wextra NoteLocalityProbe.cpp -o probe
    ./probe > locality.csv

Median total kernel time gain %, positive faster; negative slower:

| Notes | Pitch | Tile 4 | Tile 8 | Tile 16 | Tile 32 | Tile 64 |
|---|---|---:|---:|---:|---:|---:|
| 8 | held | -1.17 | -2.75 | -1.13 | -3.01 | -5.35 |
| 8 | drift | -7.18 | -1.66 | +1.34 | -3.42 | +1.25 |
| 16 | held | -3.76 | -4.20 | -.62 | -3.37 | -.54 |
| 16 | drift | -.99 | -.10 | -.07 | -2.65 | +2.38 |
| 24 | held | -2.25 | -2.56 | -4.72 | -3.20 | +2.15 |
| 24 | drift | -7.83 | -1.99 | +1.10 | -4.94 | -.69 |

Across all cases, medians -3.76/-1.79/-.31/-3.35/-.73% for respective tiles. Some individual gains and losses reflect scheduler/noise (one tile 64 repetition -49.25%). Do not claim a useful standalone locality win; reject this simple loop interchange. Full Voice objects and DSP path have substantially different working sets/cache patterns. This test answers only whether changing the order of these existing tone/VCA kernels alone is promising; not a benchmark of a full proposed engine.

## Implications of verified C16 end-to-end data

C16 48k128 six-second overlap 24 active/16 released at 16+16 and 4x. In sequential targeted actual CSV (not ABBA median), Windows p50/p99.9 saw 3.7447/4.0890 ms, table 5.5324/6.3632 ms; Mac 2.93125/6.34379 and 5.16933/12.79560 ms. Host deadline 2.66667 ms. The required *whole callback* p99.9 time reduction merely to meet that deadline is 34.8%/58.1% Windows (saw/table), 58.0%/79.2% Mac; to reach aspirational half-deadline 67.4%/79.0%, 79.0%/89.6%. Hosted scheduling variation especially large on Mac; these are arithmetic requirements on observed samples, not projections or hardware guarantees. Actual paired ABBA long-overlap values and variation remain in C16 report.

The existing sampled stages (different diagnostic build and duration, not interchangeable with callback p99.9) suggest held saw oscillator share only 27.7% Win/28.4% Mac, shared note and global costs remaining. Thus even a hypothetical free saw inner oscillator is not a credible plan to satisfy all real-time goals. A release architecture must reduce note-level work and oscillator work together. No dropping taps or oversampling, and no truncating audible tails. Do not over-promise gains from microbenchmarks.

## Next investigation only if C17 results warrant

C17 guarded compile-time synth dispatch removes generic sample and experimental branches, while retaining original maths and 4x. Examine exact paired generic/specialized native evidence before changing architecture again. If it fails, benchmark smaller control-cohort and packed hot-state changes separately from all note-processing code. Consider precomputing exact global scalar frames per bounded event-separated tile with unchanged sample steps and retaining sample-major canonical sum; avoid per-sample parameter/frame reconstruction for each note. A full note-major tile scheduler is not a drop-in change: MIDI offsets/note reset and voice pressure/fade ownership, shared LFO timeline, glide mode, phase replay, local LFO age, filter level-match global power reduction, meters and postmix state must remain correct. Precompute only independent state, preserve full rate and arithmetic order, use generic fallback for dependent configurations, and prove native fixture PCM, sample counts and event timing before any promotion. Current local result argues against prioritizing an unmeasured whole-engine loop interchange. No commercial source code or assets copied.

No subjective audition, DAW playback, native performance gains, or installer delivery are claimed.
