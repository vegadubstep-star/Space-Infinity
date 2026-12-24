# Actual partial result: render chunk accounting error, not a DSP regression

Run [51681990488](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51681990488), job159759416546, exact commit565fcb6dc7e6e15a48f4d9216d7bcc70b096dc77.
Actual Windows Server 2022 Intel64 Family 6 Model 207 Stepping 2. The
injections/configure/native compile succeeded, but the profile script
incorrectly asserted one renderBlock per host callback. It stopped
after the first 48k128 mode1 pass. The always-uploaded diagnostic
artifact17707133340 was downloaded, 8,674,899 bytes, SHA256
1b0892f196472ac8d7728b66bcd4b643545fdc21367bf6899f7abee78ddbfbba,
matches metadata; ZIP CRC passed. No 96k or nested mode3/4 data.
See [actual raw stage traces and summaries](warp-stage-51681990488/).
The five WAVs have identical format and PCM SHA256 to the exact
previous F2 48k recordings from verified artifact17805855182, despite
different runner. That's just these fixtures, not production parity.

Every one of 11250 actual host callbacks had precisely one host clock
and **two** render setup, sample loop and render-after clocks. Source
processBlock lines1088-1120 splits flexible-assigned blocks into
64-host-sample pieces. The earlier checker assumed a single render
even though this splitting is part of the established processor.
Mode1 inner route counters are zero as expected; no detailed internal
costs or route classification were obtained yet. Each case reached
24 active including16 released, no alloc/free, 2111 full24/16 no-MIDI
callbacks. Actual 10,059 total misses and 9,830 full/no-MIDI misses.
Mode1 full-overlap median host / sample loop ms:
44 2.7574/2.4928, 46 2.6825/2.4205, 47 2.8086/2.5425,
48 2.9529/2.6874, 49 3.0472/2.7830. Deadline2.66667.
Mode1 full-cohort median render setup0.1195–0.1219 and after0.1146–0.1151ms.
Clocked times, nested nonadditive, different runner: not release timing,
DSP optimization, or scheduler attribution. Full stage run needed.

Correction: add independent host chunk count at actual render call,
total rendered frames at render entry, sampled frames in each sample
loop. Require one host timer, render stage counts equal actual chunks;
legal chunks 1 or block/64, complete host-frame coverage at native rate,
sampled frames block/16 in modes3/4 and zero mode1. Case-level and every
full-overlap route/group proof remain unchanged (24*block/16 calls per
oscillator, all16 each; no scalar; four groups per stack in mode4).
Retain all 135000 planned callbacks, six mirrored passes per host and
60 same-binary PCM hash records. No change to any tracked production
DSP, original full release workflow or factory states. Local exact
injection anchors checked and GCC instrumented probe again passed
100000 exact full16 phase and mid/side comparisons with 204693
disjoint/195307 overlap route counts. Simulated count-checker tests
accept 12 valid combinations and reject 168 bad single-field counts.
Local probes not MSVC or actual native corrected profile evidence.

Separate [ladder ADAA source experiment](research-ladder-adaa-0928/NOTES.md)
archived; rejected as transparent because complex response materially
worsens against original8x, no actual CPU claim. Production remains 4x.
No release ZIP until all objective gates pass.
