# Actual Windows I/J post-filter drive field proof

2026-12-25. [Run 51735321272](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51735321272), job159933511138, commit 7912c81561b78d50503385bc06f5758e879db38a. Artifact17830136807, downloaded140,216,066 bytes, SHA256 0c6ed5b62ac8986a2e48ea14438b542f22caf18578a2e75e766930f761879b0b, ZIP189 entries all CRC verified. Windows Server2022 AMD64 Family25 Model17 Stepping1. Native processor compile and explicit CI-only experiment succeeded. Ordinary regression/factory and installer steps not part of this narrow research.

Same binary I/J/J/I at 48k128 and96k256, 7 six-second cases per pass, 2,250 callback rows each. 126,000 timed and 63,000 separate counted callbacks, 2111 full24/16 no-MIDI callbacks per pass/case. All configured 16x2 and actual max/final24 active incl16 released, zero tracked allocation/delete. All 56 stereo 24-bit WAV PCM digests independently verified: 10 original same-rate case pairs exact to previous G/H/I; 4 new case pairs exact within rate and case. Actual 56 route rows, 28 note-field rows, 168 matched cohorts, 112 pass group /56 pooled timing records independently recomputed from raw traces. Counted runs excluded from timing, raw cycle counts not measured CPU milliseconds or scheduler proof.

| rate/case | I mean ms | J mean ms | I p99.9 ms | J p99.9 ms | I misses | J misses |
|---|---:|---:|---:|---:|---:|---:|
|48k46 held|1.5033|1.4999|2.2716|1.8760|2|0|
|48k44 moving|1.5866|1.5796|2.5853|2.0406|3|0|
|48k51 tail|1.9241|1.8643|3.2903|3.0372|198|14|
|48k52 local amp drive|2.0911|1.9411|3.0476|2.9324|6|6|
|48k53 curved|1.7146|1.7160|2.7872|2.7014|6|5|
|48k54 additional unsupported pitch|2.2187|2.2272|2.9534|3.6046|8|29|
|48k55 local LFO drive|2.0520|1.8962|3.0644|2.6075|10|4|
|96k46|2.8296|2.8390|3.6366|4.1753|4315|4314|
|96k44|2.9897|2.9924|4.2090|4.4926|4316|4315|
|96k51|3.5097|3.5124|4.1696|4.0923|4316|4318|
|96k52|3.9989|3.6860|6.0002|5.0693|4406|4358|
|96k53|3.2030|3.2087|4.0437|3.8987|4316|4317|
|96k54|4.2071|4.2118|6.3082|5.8906|4406|4407|
|96k55|3.9302|3.6060|6.0745|4.8552|4406|4317|

Deadline2.666667ms. Equal-case means 48k1.870051->1.817760 ms (-2.80%), misses233->58 of31,500 per mode, full/no-MIDI227->57, max4.0204->4.4987ms. 96k3.524016->3.436598 (-2.48%), misses30,481->30,346, full/no-MIDI29,554->29,554, max7.6134->7.4231. Only two targeted cases newly share, mean reduction about 7.18/7.59% at48k and 7.82/8.25% at96k. Case54 stays unsupported and has substantial tail variation. Gains in unchanged cases cannot be credited to new proof; same runner ABBA only; different previous runner not directly comparable.

Both 52 and55 actual 6,769,272 moving local drive evaluations at48k and13,538,936 at96k in each arm, J qualifies every such evaluation, I none. 54 has exactly the same drive evaluation count but unchanged zero prepared visits/qualification. New J52/55 each 288000/576000 shared frames,6,769,664/13,539,328 prepared notes. At48k each1,640,912 decay consumed/5,128,752 omitted and4,490,240 release consumed/2,279,424 omitted; double at96k. All other field counts exact. Every rate/scenario/oscillator exact full16 aggregate calls across arms, 6,769,664 or13,539,328, no scalar substitutions. Full provenance in warp-drive-dependency-51735321272.

**Not a release.** 96k still misses every full/no-MIDI callback, including held. Source-only32 samples not accounted for in reported plugin latency109/157. Native vs 4x waveform, lifecycle, moving and nonlinear quality unresolved, no DAW/listening proof. Production4x unchanged. Next investigate actual whole-note latency/lifecycle versus source-only delay and full-rate references, not another narrow exact sharing extension merely for mean CPU.
