# Windows real pad frame-bank quick result (not a release)
Run 51882072439, job 160403514107, exact source 9588c07bce982ab52a5a49ebf7f128826f17c2ea.
The scoped native Windows 2022 build and test completed successfully on AMD64
Family 26 Model 2 Stepping 1. Artifact 17887435179: 35,294,947 bytes, SHA256
42c97617d463ceb2f7cce0ae35806edd289d28c0cb569a9656e76b2f8aa11ee8.
Downloaded and independently validated all 133 ZIP member CRCs. Native
regression, normal factory audit, installation and DAW tests were deliberately
not part of this quick candidate.
 
The independent verifier hashes all 30 actual WAV PCM payloads, checks
format/length, recorded host float SHA and factory input identities against
the previous archived mode 3 and current report, verifies the full trace
indices and counts, all recorded allocation/deletion counts, active/released
peaks and independently sums the route count pass. Recorded float hashes are
not independently recomputed from raw float audio (only 24-bit PCM is in the
artifact). All 30 within-run and prior-mode-3 comparisons are exact. This is
not evidence of subjective tone improvement, nor complete sound testing.

Both modes retain 4x, full configured positive 16x2 geometry, existing
source/filter/gain/FX behavior and no adaptive pressure reduction. Peak active
and peak released counts both 24, but the critical timed group is exactly 24
active, 16 released, zero MIDI events. The render lasts only 3.2 s, not a
complete long pad tail. Count mode proves 70,094,848 physical cached, 11,845,632
custom cached, 11,605,504 full filter groups; other new table counters zero.
All six cases pooled ABBA mode 3 vs 7: 14,110 callbacks per mode, 13,846 vs
13,670 misses. All 5,762 per-mode full 24/16/no-MIDI callbacks missed both.
 
| Case | Rate/block | Deadline ms | Full mean ms 3→7 | Full p99.9 ms 3→7 | Full misses per mode |
|---|---|---:|---:|---:|---:|
| First Light dry held | 44100/128 | 2.902494 | 7.810735→6.952455 | 11.3999→8.0962 | 900/900 |
| Open Water dry slow | 48000/128 | 2.666667 | 8.306897→7.553554 | 9.3474→8.1082 | 980/980 |
| Analog Stratus dry fast | 96000/256 | 2.666667 | 18.409753→17.154183 | 22.4743→18.8801 | 980/980 |
| Afterimage Vault dry slow | 48000/256 | 5.333333 | 16.846202→16.023716 | 18.2417→19.2119 | 490/490 |
| Wide Horizon wet held | 44100/256 | 5.804989 | 17.827792→16.932748 | 18.6374→19.4208 | 450/450 |
| Silk Foundry wet fast | 96000/128 | 1.333333 | 9.196930→8.759787 | 11.6133→9.9812 | 1962/1962 |
 
The bank reduces the pooled mean by about 4.75–10.99% in the critical group.
Two p99.9 results regress. Native wall time includes runner variation; not
thread CPU/scheduler attribution. Absolute deficit remains enormous; 96k
Analog Stratus mean needs ~84.5% further savings just to reach budget and
Silk Foundry ~84.8%. Do not claim that even perfect source-only optimization
will automatically remove this deficit. No platform gate, no beta, no
installer. Preserve the gate and original factory input/state. This archive
does not change production sources.
