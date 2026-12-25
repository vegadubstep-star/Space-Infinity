# W age-packet native research: verified results, not release
Run 51817841886, job 160197605509, commit 5110859749ce1026a5a828a72f053776c26cc5c2, Windows Server 2022 Intel64 family 6 model 207 stepping 2. CI compile and scoped experiment successful; ordinary CTest/factory audit deliberately not run. Artifact 17862318710, 198298485 bytes, SHA256 e1dd6a33e27d403730c62c772063e3f62e93ba6437f1ba27ccf602c7a9c0b78d; independently downloaded, CRC passed. Actual raw 198000 timed and 99000 separate counted callbacks, 88 exact 6s 24-bit stereo PCM hashes against prior V, 528 native count rows identical to prior V, 44 exact packet coverage rows and exact pitch/legacy coverage. Full 16x2 taps, 24 peak including 16 release tails; lifecycle57/58/56 end at zero. Zero tracked new/delete. Timing is wall time; raw cycles are not proof of thread CPU or scheduler causation. Deadline 2.666667 ms at both host rates. All raw timing statistics recomputed using linear percentile, not order statistic. Archived native logs/metrics/report/verification script in warp-age-51817841886; full raw artifact retained separately.

Equal-case means (11 cases per host, including negative pitch fallback); pooled across 49500 callbacks/mode/host. 48k V/W 2.093075/2.039458 ms, -2.56%; 4802/2861 misses. Full 24/16 no-MIDI 39836/mode, misses 4636/2754. Max 4.709/4.9926 ms. 96k 4.011392/3.935910 ms, -1.88%; 43427/43379 misses, every 39836 full-overlap callback missed in both modes; max 8.2001/9.1497 ms. No no-miss case in either mode at either rate. No 50% p99.9 headroom. Improvement is insufficient and candidate maxima and several p99.9 values regress; paired runner variation matters. No claim of stability.

## Full 24/16 no-MIDI (pooled V/W)

|Rate|Suite|Case|N/mode|Mean V/W ms|p50 V/W|p95 V/W|p99 V/W|p99.9 V/W|Max V/W|Miss V/W|
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|48000|original|46|4222|1.9272/1.8770|1.9195/1.8981|2.0058/2.0000|2.1387/2.1075|2.4907/2.4896|3.6160/2.8565|3/3|
|48000|original|44|4222|2.2328/1.9753|2.0532/1.9992|3.4931/2.0940|3.5848/2.2024|3.6928/2.5613|3.8915/2.7915|544/1|
|48000|original|51|4222|2.4022/2.2870|2.3533/2.3159|2.5328/2.4268|3.9806/2.5467|4.1140/2.7620|4.2100/3.7270|158/21|
|48000|original|52|4222|2.4404/2.3667|2.4310/2.3949|2.5409/2.5172|2.6658/2.6853|3.1698/3.0195|3.9647/3.8034|43/50|
|48000|original|53|4222|2.2487/2.1773|2.2405/2.2037|2.3373/2.3136|2.4617/2.4164|2.7618/2.8468|3.5225/3.8135|12/11|
|48000|original|54|4222|2.5159/2.4427|2.5069/2.4725|2.6210/2.5990|2.7835/2.7727|3.2081/3.1676|4.7090/4.1293|93/84|
|48000|original|55|4222|2.3712/2.2756|2.3430/2.3049|2.4735/2.4166|3.3531/2.5614|4.2434/2.9162|4.3118/3.6278|106/31|
|48000|original|56|2020|1.9353/1.2627|1.9251/1.8406|2.0104/1.9521|2.1985/2.0619|2.9022/2.3293|3.2418/3.0394|7/1|
|48000|original|57|2020|2.3613/1.5243|2.3466/2.2427|2.4799/2.3942|2.7378/2.4966|3.1464/4.2144|3.6193/4.3221|27/23|
|48000|original|58|2020|2.4909/1.6003|2.4821/2.3739|2.5958/2.5197|2.7408/2.6400|3.1093/2.9826|3.1521/4.9926|35/40|
|48000|negative|54|4222|2.7344/2.6451|2.7248/2.6790|2.8388/2.8101|3.0210/3.0236|3.3823/3.4253|4.3897/3.9462|3608/2596|
|96000|original|46|4222|3.7112/3.5731|3.6953/3.6132|3.8848/3.7943|4.0785/4.0000|4.8667/4.6189|6.1583/5.1814|4222/4343|
|96000|original|44|4222|3.9474/3.8034|3.9333/3.8510|4.1142/4.0352|4.3310/4.2515|5.1923/5.1612|5.9123/7.0821|4222/4406|
|96000|original|51|4222|4.5877/4.4278|4.5733/4.4863|4.7791/4.7105|5.0518/4.9479|5.7881/5.8146|7.8171/6.8732|4222/4406|
|96000|original|52|4222|4.7536/4.5793|4.7436/4.6463|4.9532/4.8481|5.1462/5.0623|5.4299/5.3166|5.8037/5.9466|4222/4407|
|96000|original|53|4222|4.3739/4.2076|4.3617/4.2606|4.5451/4.4665|4.7963/4.7827|5.5244/5.8387|7.2327/7.2441|4222/4406|
|96000|original|54|4222|4.8724/4.6992|4.8581/4.7682|5.0739/4.9732|5.3350/5.2313|6.0531/5.9986|8.1759/7.1396|4222/4408|
|96000|original|55|4222|4.5607/4.3898|4.5490/4.4514|4.7385/4.6430|4.9525/4.8522|5.5828/5.1956|6.4179/5.6633|4222/4407|
|96000|original|56|2020|3.7406/2.4298|3.7267/3.5158|3.8888/3.7355|4.1402/3.8738|4.9524/4.6181|6.8116/7.1701|2020/2653|
|96000|original|57|2020|4.5496/2.9478|4.5370/4.3296|4.7354/4.6024|4.9904/4.7723|5.3545/5.1944|7.4416/6.3302|2020/2766|
|96000|original|58|2020|4.8261/3.1142|4.8128/4.5930|5.0000/4.8950|5.3492/5.0847|6.6425/5.5134|7.0465/6.9409|2020/2769|
|96000|negative|54|4222|5.2843/5.1231|5.2599/5.1866|5.4844/5.3955|5.9100/5.7554|7.1778/8.9716|8.2001/9.1497|4222/4408|

## Interpretation
The unified age packet keeps W's 32-sample delayed source, individual note state, previous V output and exact tested route/lifecycle behavior; its PCM equality is to V, not the legacy 4x engine. No general sound or DAW equivalence, nor FM/scan/nonlinear solution. The negative pitch fallback remains particularly expensive; no release of this experiment. Preserve original production path at 4x, full 16x2 and factory compatibility. Next measure broader note-level dependency dataflow, not isolated tiny kernels.
