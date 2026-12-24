# Exact field-level F dependency: actual Windows result, 2026-12-24
Run [51673656549](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51673656549), job 159731892519, commit 3fd1490c1c84b7d8609989434b74bcb59f0abf65. Native compile and explicit research gate succeeded. Artifact 17805855182, 134387207 bytes, independently downloaded SHA256 017740240f4a5414570941c1c29d02a009a93c98193c9c38f5b62536c7718034, CRC all pass. Real log Windows Server 2022 AMD64 family25 model17 stepping1 AuthenticAMD. No ordinary CTest/factory audit repeated on this CI-only experiment. Production full4x unchanged, not a release gate.

Same binary D/F/F/D at 48k128 and 96k256, plus unpaired S.
Five scenarios (44,46,47,48,49) ×2250 callbacks/each pass, 4500 per
paired mode/case/rate; actual full16×2, peak and final24 notes including16
released, all zero tracked allocation/deletion. Each scenario/pass
2111 no-MIDI full24/16 callbacks. 50 same-format stress PCM records
exact to S; 168 stationary D/F PCM comparisons to S exact, independently
recomputed from WAVs (84 stationary at 48k per mode). No 96k stationary
claim. All hashes and formats checked. Actual sampled spectral/mono/
stereo/level/step rows retained. This only verifies same existing
experimental slew+clean warp waveform, not parity to production 4x.

Pooled raw wall statistics (linear percentiles, 2.66667 ms deadline):
| rate | scenario | mean D→F ms | p99.9 D→F ms | misses D→F /4500 |
| --- | --- | --- | --- | --- |
|48k|44 moving|2.32277→2.29196|3.51977→3.04569|168→11|
|48k|46 held|2.19824→2.21439|2.53175→2.56649|1→4|
|48k|47 local mix|2.43707→2.32167|3.73017→2.70791|197→9|
|48k|48 mix/res/noise/width|2.43894→2.38491|3.14148→2.79069|56→21|
|48k|49 unsupported sustain|2.43869→2.44642|3.40013→3.10984|54→48|
|96k|44 moving|4.43192→4.42742|5.36685→5.02929|4406→4406|
|96k|46 held|4.32732→4.31060|6.64742→4.85230|4406→4406|
|96k|47 local mix|4.65281→4.48741|5.41654→5.38476|4406→4406|
|96k|48 mix/res/noise/width|4.74037→4.61009|5.84201→5.44719|4406→4409|
|96k|49 unsupported sustain|4.73570→4.73175|5.55491→5.19571|4406→4407|

48k equal-case mean2.367143→2.331873 (-1.49%); 476→93 misses (full
24/16 no-MIDI465→90), max4.535→4.5964. 96k4.577624→4.513452
(-1.40%), 22030→22034 misses, all21110 full/no-MIDI in both missed,
max8.088→7.9491. This is not a whole-engine gain or stable real-world
result. Held and unsupported cases show run-to-run variation even
when the same branch executes. Raw cycles and matched groups do not
establish thread CPU or scheduler attribution. Need measured source
vs note-level high host-rate breakdown before further architectural
changes; not another unproved phase packet.

Coverage independent of timed passes: each rate/case/mode exactly
6,769,664 (48k) or13,539,328 (96k) full16 mirror calls AND PWM calls,
zero scalar. D shares44 only; F44/47/48 at both rates share 288,000/
576,000 frames, 6,769,664/13,539,328 prepared notes. Held46 and
unsupported49 do not share. 47 exact local mix differs 6,769,272/
13,538,936 times;48 all five local fields each same counts. No
unexpected local-field count. Moving562 slew starts/completions and
53,952/107,904 advances each osc; held zero. No hidden quality cuts;
Signature drift and original phase trajectories retained.

Actual native report, log, 50 callback rows,60 pooled rows,100 grouped
raw-stat rows,106 matched miss groups,50 recomputed exact PCM hashes,
168 stationary exact hashes,20 count records archived under
[warp-partial-51673656549](warp-partial-51673656549). Raw audio/traces
in verified artifact; no subjective or DAW claim. 
