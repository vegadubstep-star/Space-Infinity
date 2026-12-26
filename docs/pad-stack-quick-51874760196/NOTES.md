# Actual Windows real factory pad quick results (51874760196)

Run 51874760196, job 160380004435, exact commit
4eda5a83db079726c4643a4ced18f74c14cd48d4. The diagnostic compiled and ran
successfully. This is **not** a beta or final candidate acceptance. The normal
regression/factory suite and installer checks did not run. No DAW or subjective
listening performed. The production engine remains the original 4x.

Actual artifact 17884470338, downloaded 49,406,270 bytes, SHA256
9a8bd5492c49e1d200b54cacb1622f49ef9da65903d50d0de7b7e37e888a401b,
all ZIP member CRC checks passed. Windows Server 2022, AMD64 Family 25 Model 17
Stepping 1, AuthenticAMD. Raw trace, WAV and input/host-float hash files inside
the artifact. The attached compact CSVs are from the actual run, not projections.

Same binary 0/3/3/0 original 4x / combined candidate, extra 1/2 attribution
(single pass each, not ABBA), separate count mode3. Six actual loaded factory
inputs, explicit full 16x2 positive geometry each block, full 24 active/16 release
overlap, zero tracked C++ new/delete/bytes; peak 24 active and 24 released (not
simultaneously 24 held). 3.2-second tests truncate the long tails deliberately;
not a beta qualification. 42 exact host float SHA/24-bit PCM/input comparisons,
actual WAV and callback counts independently validated.

| Pad | host/block | full callbacks/mode | mean 0 -> 3 ms | p99.9 0 -> 3 ms | deadline ms |
|---|---|---:|---:|---:|---:|
| First Light dry held | 44100/128 | 900 | 15.2062 -> 7.80694 | 23.9255 -> 8.8501 | 2.90249 |
| Open Water dry slow | 48000/128 | 980 | 15.6496 -> 8.67057 | 17.5717 -> 9.6972 | 2.66667 |
| Analog Stratus dry fast | 96000/256 | 980 | 33.1627 -> 18.8418 | 38.8318 -> 23.3766 | 2.66667 |
| Afterimage Vault dry slow | 48000/256 | 490 | 19.9031 -> 18.1273 | 21.1789 -> 19.1384 | 5.33333 |
| Wide Horizon wet held | 44100/256 | 450 | 19.7757 -> 18.7042 | 22.1964 -> 21.0473 | 5.80499 |
| Silk Foundry wet fast | 96000/128 | 1962 | 16.5777 -> 9.46170 | 22.4495 -> 10.9304 | 1.33333 |

**All 5,762 full-overlap/no-MIDI callbacks missed in BOTH modes.** All
callbacks 14,110 original misses vs 14,034 candidate misses. Full-overlap
mean savings 5.4–48.7% yet deficit is large; no causal thread CPU/scheduler
assertion and no cross-run speed inference versus narrower prior native probes.
Physical cached 70,094,848 and custom cached 11,845,632 source calls, all other
new source path counters zero. Geometry checks establish configured positive
taps each block; they do not establish both oscillator gains were nonzero
during every note/frame. New route counters do not cover all original routes.
Dry correlation .9939–.997 and wet .926/.938; exact baseline preservation is
not a claim that the baseline width or subjective pad sound is ideal. The
actual six loaded wave pairs are (0,7),(38,7),(1 warp3,7),(30,4),
(0,2 warp3),(6,2 warp3). Do not substitute authored TSV for actual loaded state.
Keep original input identity and actual waveform, modulation and wet FX.

Next: combined note/control/source architecture with exact high-rate
fallback, measured genuine worst-case benefit; not merely more isolated
table tweaks or unqualified lowering of the nonlinear filter engine.
