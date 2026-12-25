# Actual two-rate local amp dependency result — 25 December 2026

[Run 51712584173](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51712584173), job 159860002693, exact head 8afe8724429e78c2524bc467da929a8ea6d1aa1d, completed SUCCESS (native compile and narrow research only). Windows Server 2022 Intel Family 6 Model 207 Stepping 2. Artifact 17820552484 downloaded 181,124,497 bytes, SHA256 e457968d1dbce50bdfe4af81d6050b0a3d54eb8375a3d52cb59f61cf4c95cea9, CRC verified. Native full release regression and 119 audit were intentionally not repeated here; no packaging or DAW playback. No production change.

9 cases at48k128 and96k256, same binary E/G/G/E, 2,250 callbacks/case/pass, 162,000 timed callbacks and 81,000 counted separately. Exact 72 PCM files (18 four-way parity groups) rehashed from actual WAV frames and all raw callback timing, matched group, route and metric rows independently recomputed. All cases full 16x2, peak/final 24 active including 16 release tails, no tracked allocations/deletions, 2111 full/no-MIDI callbacks per case/pass. Full16 route per oscillator per counted pass exactly 6,769,664/13,539,328 at48/96; E/G all event counts identical. 48k local decay prepared visits 1,640,912 for 51 and 53; tail release 4,490,240 for51 (curved release zero), curved release 4,490,240 for53 (tail zero); 96k double all three. Each actual sustain/decay/release differs from shared controls on 6,769,272 /13,538,936 visits. Unknown route case52 fails closed. All original test qualification retained.

Both E/G still use delayed aggregate native clean saw mirror/PWM with unresolved source-only extra32 samples (host reported latency unchanged at109/157 samples at48/96 kHz), no age-aligned downstream filter or control state. PCM parity only proves G against this same imperfect experimental E, not production 4x or perceptual equivalence. Timing deadline 2.66667 ms, independent pooled percentile linear interpolation.

| Rate | Case | E mean ms | G mean ms | E p99.9 | G p99.9 | E misses /4500 | G misses /4500 |
|---|---:|---:|---:|---:|---:|---:|---:|
|48000|44|1.85511|1.74016|3.94650|2.37561|284|0|
|48000|46|1.65401|1.64523|2.77091|2.19639|6|0|
|48000|47|1.88321|1.80306|3.89611|3.29484|268|17|
|48000|48|1.89704|1.89795|2.58075|3.23977|3|16|
|48000|49|1.97917|1.91978|2.80407|2.82662|6|9|
|48000|50|1.97334|1.90733|2.71713|2.61837|6|4|
|48000|51|2.15396|2.11565|2.78752|3.38278|12|31|
|48000|52|2.23476|2.24063|2.78950|3.38095|22|65|
|48000|53|2.04208|2.01992|2.65871|3.75903|4|56|
|96000|44|3.25213|3.25493|3.91833|4.22630|4316|4316|
|96000|46|3.08813|3.07785|4.26953|4.08282|4317|4317|
|96000|47|3.37512|3.37535|6.28713|6.46817|4318|4317|
|96000|48|3.58997|3.61254|5.45839|5.76230|4330|4340|
|96000|49|3.75974|3.62106|5.14190|4.73657|4405|4347|
|96000|50|3.77304|3.62414|4.98529|5.33271|4402|4358|
|96000|51|4.10595|4.04258|4.98976|5.22811|4406|4406|
|96000|52|4.28717|4.27592|6.35592|6.58592|4407|4406|
|96000|53|3.90405|3.82728|4.97061|5.55923|4407|4404|

48k equal-case mean E→G 1.963630→1.921078 ms (−2.17%), total misses611→198, full/no-MIDI581→191, max6.6309→6.5176ms. 96k mean3.681700→3.634628 (−1.28%), misses39308→39211, **full/no-MIDI37998→37998**, max9.3433→9.6992. Worst-case fails both rates. Sampled case44 unchanged DSP between E/G despite improvement at48k, and fallback52 not optimized; runner variation evident, no scheduler attribution from raw cycle counts. No cross-run hardware comparisons. The field proof alone cannot close the 96k or 4x production deficit.

The verified new envelope routes are a useful exact dependency result, not a release-ready speedup. Next research profiles actual G after the aggregate architecture change, with a separate coarse clock and sampled note/stack/event clocks and real PCM/count verification so that the next optimization targets measured costs. Do not use clocked results as release timing; further substantial architectural changes and FM/scan/nonlinear/motion/lifecycle quality work are still necessary. Keep production 4x and all prior gates.

Raw archive available at the cited run; 72 timing,144 trace-group,72 pooled,216 matched cohort,72 coverage,72 PCM metric,18 parity and36 field rows plus native logs and compressed report committed here. independent.py takes extracted artifact subdirectory and output directory. All rows independently verified to exact or floating tolerance against the runner report.
