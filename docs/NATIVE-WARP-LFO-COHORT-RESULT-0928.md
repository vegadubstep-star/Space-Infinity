# X result: actual native Windows LFO cohort experiment, 25 December 2026

Run 51831784000/job 160242063947 on exact commit 2418d7e8f5bcb264cd3567a5e6fcce40531f6ba1 completed success. Windows Server 2022 Intel64 family 6 model 207 stepping 2. Artifact 17868051805 independently downloaded 198,298,615 bytes, SHA-256 ace787a952279eb4fcb4da238e6bd5cad867ac67f6420d4b71825fa76d0a3537, ZIP CRC verified. This is a diagnostic, not a release/native-production equivalent. Full ordinary CTest and preset audit skipped as intended on explicit research workflow.

Independent verification of raw 198,000 timed and 99,000 separate count callbacks, 88 six-second 24-bit stereo PCM hashes exact to prior actual W and each other, 528 previous-exact native route rows, 44 age-packet and 44 LFO-cohort rows, pitch and all callback coverage. Each scenario/pass 2,250 callbacks at 48k/128 or 96k/256, full 16x2, 24 peak incl16 released, zero tracked new/delete; lifecycle termination as before. W/X/X/W in the same binary. Both rates 11 cases, 49,500 timed callbacks/mode including 39,836 actual full24/16 no-MIDI. 2.666667ms deadline. No original production 4x source change.

| Host | group | W mean ms | X mean ms | W misses | X misses | worst case p99.9 W / X ms | max W / X ms |
|---|---|---:|---:|---:|---:|---:|---:|
|48k|all|2.118325|2.081518|4782|3868|3.865510 / 3.848641|4.6969 / 4.6671|
|48k|full no-MIDI|2.363646|2.322246|4606|3720|3.977753 / 4.338000|4.6969 / 4.6671|
|96k|all|3.973493|3.948629|43330|43337|6.523575 / 7.039175|8.4601 / 9.5160|
|96k|full no-MIDI|4.435434|4.404885|39836|39836|6.544369 / 7.073786|8.4601 / 9.5160|

Means equal-weight across scenarios; p99.9 is the worst per-case pooled linear percentile, not a pooled cross-case percentile. At 48k 0->1/11 no-miss cases, 96k 0->0/11. Original held46 and moving44 benefit at 48k (238->6 and353->1 of4500), but held46 is explicitly no-local-LFO, so that change cannot be attributed directly to cohort sharing; negative54 still 3574->3513. At96k every full overlap missed regardless of candidate. Worst tails at 96k regressed. No scheduler attribution, raw cycles are not thread CPU.

Actual separate positive local-LFO cases44,51–55: 48k X 6,769,664 visits,5,923,456 hits,846,208 calculations,0 nonadjacent, 4,597 builds,13,504 groups,108,032 members per case; 96k 13,539,328 visits,11,846,912 hits,1,692,416 calculations,0 nonadjacent,9,097 builds,26,726 groups,213,808 members. W and46/56 zero; negative54 qualified same cohort sharing but keeps exact local-pitch fallback. No demonstrated nonadjacent benefit. The additional dataflow does not solve current callback cost, particularly 96k. The sound parity is scoped to prior non-production W, not original4x, FM/scan/nonlinear or perceptual proof. Do not ship; no subjective DAW, plugin install/upgrade/uninstall or Mac gate run here.

Raw callback traces/PCM retained in full artifact locally; all CSV, paired rows with explicit keys, compressed report, logs and independent verifier accompany this result. The 4x production path remains unchanged. The next design needs substantially broader source/downstream rate/dependency restructuring, not more small exact microkernels without whole-system budget.
