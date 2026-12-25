# Completed native U noise age and drain research — not a release

25 Dec 2026. [Run 51795384814](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51795384814), job160126081344, commit 18d48dfdc2c981de446265d7d9833a20a8d97c71. Windows Server 2022 Intel64 Family6 Model207 Stepping2, GenuineIntel. Actual native compile and isolated probe success. Ordinary regression, full factory audit and packaging intentionally skipped. Artifact17854096240 downloaded223259503 bytes; SHA256 7325f9d4153bb64e1bf0e063a69d1089d94610b59ad5b3d07059e14218d8384e matches GitHub; all ZIP CRC pass. Independent local verifier recomputed 100 stereo PCM digests, 225000 timed/reference callbacks across both rates (45000 per N/U rate,22500 B per rate), 200 groups,80 pooled rows, 80 full16 route rows and 40 each noise, drain, age, pending, filter and residual partition records. N/B previous PCM exact, all 48k U exact to partial previous result, six no-noise Q pairs per rate exact, U intra-mode exact both rates. Actual full16x2, 24 peak, 16 release overlap, zero tracked callback allocation/delete, retirement to zero on56–58. Separate actual count runs 90000 callbacks. Raw download local; tables, compressed report and all 14 native logs archived in warp-noise-age-51795384814.

|host/case|N mean ms|U mean ms|N p99.9 ms|U p99.9 ms|N misses|U misses|N→U aligned relative error vs B dB|
|---|---:|---:|---:|---:|---:|---:|---:|
|48000/46|1.9080|1.9414|2.6312|2.6111|4|4|-26.82 → -62.52|
|48000/44|2.0896|2.0469|3.6921|2.5491|213|1|-28.73 → -63.87|
|48000/51|2.3667|2.3666|4.1640|3.2000|91|49|-30.33 → -65.96|
|48000/52|2.4220|2.4465|3.0058|3.0837|71|119|-30.31 → -62.59|
|48000/53|2.2308|2.2589|2.8998|2.8713|15|21|-28.59 → -70.18|
|48000/54|2.6751|2.6997|3.3098|3.4025|3255|3655|-30.91 → -54.52|
|48000/55|2.3310|2.3589|3.2157|2.9461|41|41|-30.22 → -64.63|
|48000/56|1.2933|1.3099|2.3636|2.4167|0|1|-33.39 → -72.15|
|48000/57|1.5647|1.5805|4.2169|4.3842|38|33|-36.15 → -73.90|
|48000/58|1.6504|1.6663|3.0439|3.7421|93|166|-34.94 → -93.17|
|96000/46|3.5976|3.6760|4.6149|4.4414|4349|4377|-27.15 → -73.31|
|96000/44|3.8132|3.8918|4.6899|4.5295|4405|4406|-29.55 → -75.49|
|96000/51|4.4750|4.5353|5.3822|6.5591|4406|4408|-31.17 → -77.31|
|96000/52|4.6158|4.6837|5.4075|5.9057|4408|4408|-31.41 → -70.85|
|96000/53|4.2486|4.3066|5.6081|5.0988|4406|4406|-30.26 → -72.76|
|96000/54|5.0958|5.1563|6.5027|6.4972|4408|4408|-33.71 → -63.38|
|96000/55|4.4377|4.4986|6.0921|6.1198|4407|4407|-31.28 → -76.53|
|96000/56|2.4500|2.5006|5.6918|4.4793|2636|2694|-33.62 → -80.72|
|96000/57|2.9717|3.0240|5.5486|5.2861|2766|2767|-37.01 → -82.55|
|96000/58|3.1470|3.1915|5.9639|5.4907|2768|2770|-40.89 → -96.56|

Deadline2.666667ms. Equal-case mean48k 2.053167→2.067574ms (+0.70%), misses3821→4090/45000, full24/16 no-MIDI3689→3952, max5.1305→4.5727. 96k3.885247→3.946447 (+1.58%), misses38959→39051/45000, full24/16 no-MIDI35614→35614, max8.8942→8.8369. No stable CPU or headroom gate. Case54 alone 3655/4090 U 48k misses (89.4%) and all full-overlap96k misses; local pitch route disqualifies note control sharing. This is not the only 96k bottleneck: held46 also misses most callbacks. No attribution of Intel/AMD differences across runs. No causal scheduler conclusion from raw cycles.

U51–53 actual active noise in each: 48k6769664 visits,6769272 generated,6768504 emitted,11776 old; 96k13539328 visits,13538936 generated,13538168 emitted,11776 old. Generated minus emitted768 = final24 notes x32 samples. Every old packet drained in those fixtures; all other cases noise zero (54 overrides only noise target with pitch25). Old source counts and energies exact N/U, no future speculative event correction. 48k/96k U51–53 outside MIDI windows -96.54/-71.94/-96.48 and -108.35/-77.70/-109.18dB; 54 -71.71 and -77.46. Local drive age may explain part of steady52/54 residual but not demonstrated; prior mode2 research not a general answer. B same-rate native causal comparator, aligned extra source delay32, not ideal or legacy4x; not proof of PDC, arbitrary waveform and moving/nonlinear quality, or subjective listening. U jointly includes Q drain and noise-age work; do not isolate benefit of noise age vs absent Q noise cases.

Production remains4x. Next exact opt-in note dependency research for actual 54 hotspot; 96k source/control architecture remains open. No production switch or installer.
