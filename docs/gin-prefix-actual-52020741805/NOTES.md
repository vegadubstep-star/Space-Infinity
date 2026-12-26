# Actual Windows processor prefix scheduling — run 52020741805

Commit 61c25d8030edc02a5adf300e34d847dc3ab59af0, job 160844271930 completed SUCCESS. Artifact 17941557493 downloaded independently: 201874885 bytes, SHA256 45218c6c256bcc37fd6e8b5be77b70e873cca4a6e612715cfb8836da908515b5, all 535 ZIP members CRC verified. Windows 2022 AMD family 25 model 17 step 1. The accompanying verify.py and logs are independent checks of the actual artifact, not a replacement for its raw files.

72 WAV PCM / host float / original factory and complete semantic loaded state / latency-free trace and zero allocation checks, 48 pooled stats and 12 numerical screens pass. 50/72 raw loaded-state identities; only the known fresh Rack UI slot UUID and corresponding Fold reference normalized for semantic state. Direct original helper gate 2,433,024 note ages, 147456 complete numeric checks, 1064448 memo hits. Exact63↔79 and bounded71↔87 bitwise PCM and float parity. Worst bounded-vs-exact relative residual -135.673244 dB, peak 4.76837158e-7.

Performance did NOT pass. Actual median full mean savings 63→79 -0.8773% (range -1.409 to +1.886), 71→87 -1.9793% (range -2.211 to -1.655). All callback misses out of 14110 for modes63/79/71/87: 12732/12723/12717/12718. Each missed ALL 5762 full24 active/16 released/no MIDI callbacks. Mode71 mean/p99.9/deadline milliseconds per case:
- 5.6411 / 6.4050 / 2.90249
- 5.6324 / 6.4863 / 2.66667
- 11.2878 / 15.5543 / 2.66667
- 11.5936 / 17.7703 / 5.33333
- 11.3902 / 12.7496 / 5.80499
- 5.8968 / 9.3106 / 1.33333

Count-only sampled mode71 attribution shares within five marked intervals: prefix 46.0–47.5% (~1639–1663 ns per 8-note group-age), source 19.8–20.5%, A/B+rest 16.8–19.3%, primary 3.7–4.1%, tail 11.0–11.3%. Excludes other callback stages, clocks and sampled instrumentation have overhead, not full callback timing. Even entirely eliminating that measured prefix alone cannot plausibly meet all deadlines. Reject scheduling promotion. Preserve mode71 time tile as the reference.

3.2s partial tail; six forced dual8 stress cases only. No ordinary 108 regression /119 factory /installer /DAW qualification, no legacy playback or release. No production change.
