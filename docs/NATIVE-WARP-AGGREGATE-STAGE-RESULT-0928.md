# Actual G aggregate profile — 25 December 2026

[Run 51720363433](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51720363433), job 159885314749, exact head 4fbbbaaa2fc7ebcd5ec41993d9960d02d031f3ab, completed SUCCESS. Artifact 17824780581, downloaded 60,234,955 bytes, verified SHA256 f8c61f291ab7863580253aa55bad359e284f786ac613f26ec6a678d3f81ca769, ZIP CRC valid. Actual Windows Server2022 Intel Family6 Model207 Stepping2. Native build, clocked profile and exact waveform comparisons passed; full ordinary CTest/factory gates deliberately not repeated on research-only injections.

Independent raw verification: 243000 callback rows matched one for one to 243000 stage rows; 432 matched cohorts independently recomputed, 108 timing and 108 full-overlap groups, all 108 reported PCM digests exact against prior G; 18 retained WAVs rehashed with correct format. Full 16x2, actual 24 active incl16 released, zero tracked allocation/deletion. All 2111 full/no-MIDI per pass/case (4222 per mode/case). Source delay remains32 samples, original reported plugin109/157, still unresolved. Same waveform in modes1/3/4. The clocks materially perturb timing; do not interpret these as uninstrumented ABBA or sum nested medians.

| Host | Mode | Mean of 18 actual case/pass means ms | Misses /40500 | Full/no-MIDI misses /37998 | Max ms |
|---|---:|---:|---:|---:|---:|
|48000|1|2.226320|1620|1535|5.4479|
|48000|3|2.308548|3677|3535|6.0755|
|48000|4|2.354877|4754|4572|6.0439|
|96000|1|4.190406|39615|37998|11.0449|
|96000|3|4.330189|39656|37998|11.7677|
|96000|4|4.427975|39651|37998|12.3164|

Full/no-MIDI mean of the two pass medians for each case/rate (microseconds). Mode1 coarse actual callback components. Mode3 and 4 sampled 1/16 internal frames, including outer clocks, so **not additive CPU**. Full raw stage ordinals are in the original artifact. All96k full/no-MIDI miss all three modes. Deadline 2.66667ms.

**48000 Hz mode 1**

|Case|host_total|sample_loop|
|---:|---:|---:|
|44|2093.8|1838.7|
|46|1983.6|1734.0|
|47|2128.7|1876.3|
|48|2257.6|2005.5|
|49|2243.2|1992.3|
|50|2243.3|1994.0|
|51|2487.4|2232.2|
|52|2609.9|2356.8|
|53|2382.1|2130.6|

**48000 Hz mode 3**

|Case|host_total|sample_loop|voice_loop|note_controls|filter_envelope|amp_envelope|source_stacks_routing|stack|
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|44|2182.5|1930.3|193.9|5.5|8.4|9.7|85.2|56.4|
|46|2097.1|1847.7|189.9|5.5|8.3|9.7|85.2|56.4|
|47|2195.9|1947.3|193.8|5.4|8.4|9.7|84.3|56.0|
|48|2294.1|2046.6|196.4|5.3|8.4|9.8|83.4|55.5|
|49|2368.6|2114.4|201.7|5.7|8.6|9.8|85.5|56.6|
|50|2351.2|2099.1|201.2|5.7|8.7|9.7|85.2|56.5|
|51|2583.3|2330.3|222.2|23.9|8.8|12.4|85.4|56.6|
|52|2720.6|2464.8|231.1|24.2|9.6|11.5|86.0|57.1|
|53|2494.2|2240.0|214.0|24.1|8.7|12.9|80.5|57.0|

**48000 Hz mode 4**

|Case|source_stacks_routing|stack|aggregate_prepare|aggregate_tick|aggregate_output|aggregate_event|
|---:|---:|---:|---:|---:|---:|---:|
|44|127.2|98.9|12.3|47.1|9.2|9.8|
|46|130.1|100.8|12.6|47.8|9.3|9.8|
|47|128.3|99.5|12.5|47.4|9.2|9.8|
|48|129.9|101.0|12.6|48.0|9.3|9.8|
|49|130.3|101.2|12.6|48.1|9.3|9.9|
|50|129.6|100.7|12.5|47.9|9.3|9.8|
|51|129.6|100.7|12.5|47.8|9.2|9.8|
|52|129.7|100.7|12.6|48.0|9.2|9.8|
|53|124.5|101.0|12.6|48.0|9.3|9.8|

**96000 Hz mode 1**

|Case|host_total|sample_loop|
|---:|---:|---:|
|44|3943.6|3452.1|
|46|3763.4|3279.6|
|47|4039.3|3543.8|
|48|4104.6|3633.4|
|49|4149.2|3675.8|
|50|4094.1|3628.0|
|51|4683.5|4211.4|
|52|4937.2|4458.3|
|53|4655.0|4164.6|

**96000 Hz mode 3**

|Case|host_total|sample_loop|voice_loop|note_controls|filter_envelope|amp_envelope|source_stacks_routing|stack|
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|44|4116.2|3628.2|371.9|10.9|17.0|19.5|157.0|100.0|
|46|3888.2|3410.1|358.8|10.9|16.6|19.2|154.4|98.2|
|47|4138.5|3658.3|365.4|10.7|16.6|19.1|153.3|97.8|
|48|4362.0|3882.2|377.4|10.6|16.6|19.2|153.4|97.9|
|49|4279.3|3808.8|372.1|11.0|16.4|18.8|150.8|96.1|
|50|4388.7|3909.8|378.8|11.1|16.9|19.0|153.8|98.2|
|51|4820.2|4339.9|419.9|46.8|17.1|24.6|153.8|98.0|
|52|4979.6|4504.4|429.3|46.6|18.5|22.2|152.5|97.2|
|53|4616.2|4136.4|401.6|46.6|16.8|25.4|143.5|98.3|

**96000 Hz mode 4**

|Case|source_stacks_routing|stack|aggregate_prepare|aggregate_tick|aggregate_output|aggregate_event|
|---:|---:|---:|---:|---:|---:|---:|
|44|231.6|175.7|24.5|72.3|17.9|10.0|
|46|232.2|176.3|24.7|72.4|18.1|10.0|
|47|228.6|173.8|24.2|71.7|17.8|9.9|
|48|226.4|171.9|24.1|71.1|17.6|9.8|
|49|225.1|170.9|24.0|70.8|17.6|9.9|
|50|231.3|175.7|24.4|72.3|17.9|10.1|
|51|241.0|183.0|25.4|75.5|18.6|10.5|
|52|239.3|181.8|25.4|75.0|18.4|10.5|
|53|231.5|184.4|25.5|76.0|18.8|10.4|

The measured current G stack/routing still dominates individual sampled categories; at96k case44 mode3 157.0us including nested stack100.0us, voice-loop371.9us. Case51 local note controls46.8us (case44 10.9), and case52 unsupported fallback46.6us; case53 46.6us. Mode4 nested aggregate tick about72–76us, prepare24–25us, output18–19us, event deposition10us **inside tick**. Thus event deposition alone cannot explain the deficit. Next transparent narrow research specializes the entire qualified source dispatch, uses the existing voice phase bank directly and avoids impossible split masks, then separately avoids evaluating local release/decay durations that no current prepared envelope stage can consume. Keep the unsupported route unchanged, retain exact event counts and output digests. This will not by itself solve large 96k deficit, source-only latency/lifecycle, or broad FM/scan/nonlinear sound gaps; no production adoption. Local age-retirement transport separately rejected on adversarial cost; see research-age-flush-0928. Production full4x unchanged.
