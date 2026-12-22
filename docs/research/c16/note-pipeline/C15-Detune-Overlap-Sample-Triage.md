# C15 native Windows: detune, steady release workload and sample continuity
Evidence run 51141326926 / job 157937531695 / artifact 17588810510. Verified
SHA256 96d6379bd4e63f85ec008c7d3059e05ee0924612362591c451a59cbab8007b3d.
Reproducible extraction C15-Evidence-Triage.py. Three accompanying CSVs
retain raw paired aggregate timing metrics, event counts and sample windows.

## Detune vs actual deadline
Matching ABBA trial pairs on the same native Windows runner, 16+16 taps,
8 triggered MIDI notes, 128 host frames; values here are the median of
two trial means/p99s. Held 0/.75/1 detune and repeated opposed A/B
automation every fourth callback are separate fixtures. Release-overlap
scenario 13 disables adaptive tail pressure, and six-second repeated
chords scenario 23 also disables it.

| Rate / oscillator | held zero mean ms | held .75 mean ms | held max mean ms | automated mean ms | held .75 p99 ms | automated p99 ms |
|---|---:|---:|---:|---:|---:|---:|
| 48k saw | 1.2611 | 1.2451 | 1.2636 | 1.3112 | 1.4757 | 1.5218 |
| 48k table | 1.7343 | 1.6743 | 1.6909 | 1.7179 | 1.9354 | 1.9535 |
| 96k saw | 1.2546 | 1.2488 | 1.2519 | 1.3753 | 1.4467 | 1.6987 |
| 96k table | 1.6637 | 1.6391 | 1.6419 | 1.6729 | 2.0283 | 1.9109 |

No monotonic material independent held detune cost in these fixtures.
Automation adds ~5.3% and ~10.1% median mean for saw, ~2.6% and ~2.1%
for table, at 48/96k. 96k automated saw 338/376 deadline misses vs
18/376 held .75; not negligible in tight workload. At 96k table all
376 callbacks exceed the 1.333ms deadline even when detune is zero.
No isolated stage-cost inference from paired aggregate timing alone.

At 48k/128, overlap (scenario 13) saw mean 2.3760, p99 3.2254 ms and
93/188 misses; table 3.3150, p99 4.9729 and 140/188 misses. 6-second
repeat saw mean 2.9829, p99 3.3291, p99.9 3.5490 and 4315/4500 misses;
table mean 4.4527, p99 4.9932, p99.9 5.5316 and 4406/4500 misses.
24 active and at least 16 released, full taps and entire tail workload.
2.667ms deadline at 48k/128. These proportions are actual controlled
offline callback measurements, not DAW dropout counts.

The trace data isolates note-event callbacks from no-event overlap.
Across traced full-tap eight-note scenario-23 fixtures, candidate 4267/4312
overlap-no-event blocks miss, and 4316/4316 max-polyphony blocks miss.
Scenario 1: 2685/3031 overlap-no-events miss and 2071/2078 max-polyphony;
scenario 13: 1368/1448 and 987/988. Note-event counts are much smaller
(66/116, 34/48 and 94/98 respectively). Groups overlap: don't add
them as distinct counts. This demonstrates a sustained note workload
bottleneck, not merely MIDI/reset spikes. Scoped allocation counters in
paced host and targeted tests remain zero. Scheduler variation and
distinct callback fixtures are still present.

Paced processor test on the same runner, 1800 callbacks at 48k/128:
single instance 1050 compute misses, 1044 late starts, 1425 late
completions, p99.9 3.5194 ms; editor painted offscreen 79 frames,
1062 compute misses/1435 late completions, p99.9 5.5032 ms; two
instances 1472 compute misses/1781 late completions, p99.9 7.2717ms.
These are NOT FL Studio, Logic or actual audio-device output.

## Sample continuity analysis
18 sample renders, 102 event windows, all C15 candidate vs C14b
RMS-matched null exactly 0 (no new sample quality regression).
At 48k/128 isolated sample initial slope acceleration relative local
peak -46.49dB, trim start -55.87dB, end clamp -50.07dB, trim+reverse
-52.51dB and note-off -59.34dB; actual 24-note sample stealing
fourth chord -49.20dB. In hybrid scenario 36 (a synth layer with
16+16 and sample oscillator), raw max second difference is relatively
high as expected for a rich synth waveform (-10 to -13dB relative local
peak). Crucially, event-to-prior acceleration change for the three
live reverse switches is only +0.07, +0.36, +0.04dB; note-off -0.64dB.
That mixed rendering is not an isolated sample discontinuity measurement.
Pure sample reverse switches do increase acceleration versus very
smooth pre-event source; their absolute peak-relative level remains
-51 to -69dB across rates. No new defect inferred from these proxy
metrics alone. Need actual audio audition, more varied imported sample
fixtures (including stereo, hard transient, nonperiodic, unequal
endpoints, forward/reverse loop), and previous saved project tests.
No guarantee of absence of every sample click. No release approval.
