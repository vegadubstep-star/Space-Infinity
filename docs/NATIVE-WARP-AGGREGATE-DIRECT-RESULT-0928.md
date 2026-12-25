# Actual G/H/I direct route and stage-consumed amp result, 25 Dec 2026

[Run 51727792550](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51727792550), job159909444602, exact commit cd0302f56e2c8c9a8fb38ee37632350b300a2d18. Windows Server2022 AMD64 Family25 Model1 Stepping1. Native compilation and the narrow research comparison completed successfully, not a production release. Artifact 17827965864, downloaded 271,766,507 bytes, SHA256 0cdc4fa4ca9456a10f733d04fc1489deb5415fea716c7579612127c47f7c5e9e, 339 entries CRC verified. Complete real traces and WAVs retained in original artifact; archived eight CSVs, compressed report, 18 native logs and independent.py.

Independent verification recomputed all 243,000 timing traces, 216 pass and 108 pooled rows, 648 matched cohorts, 108 actual coverage records and independently rehashed all 108 full stereo 24-bit six-second WAV PCM against the previous G reference. Every one was exact. No claim of equivalence to the 4x production engine. Each case/pass 2250 callbacks, 2111 full24/no-MIDI incl16 release; all16x2, zero tracked new/delete. Count runs separate. G/H/I/I/H/G order, both rates and 2.666667 ms deadline. Each mode/rate 40,500 timed callbacks, 37,998 full/no-MIDI.

## Whole-callback evidence

| rate | mode | Equal-case mean ms | deadline misses | full24/16 no-MIDI misses | max ms | zero-miss cases |
|---|---|---:|---:|---:|---:|---:|
| 48000 | G | 2.628953 | 16110 | 15552 | 6.4467 | 0/9 |
| 48000 | H | 2.430917 | 9325 | 9079 | 5.7241 | 0/9 |
| 48000 | I | 2.399908 | 5480 | 5331 | 4.2557 | 0/9 |
| 96000 | G | 5.130033 | 39680 | 37998 | 11.4698 | 0/9 |
| 96000 | H | 4.658914 | 39674 | 37998 | 9.9843 | 0/9 |
| 96000 | I | 4.603420 | 39666 | 37998 | 11.6677 | 0/9 |


48k direct H reduced mean 7.53% vs G; I reduced 1.28% vs H (8.71% vs G). 96k direct H reduced mean 9.18%, I 1.19% vs H (10.27% vs G). All 37,998 96k fully overlapped no-MIDI callbacks missed in every mode. 48k likewise no case had zero misses and every case exceeded p99.9 deadline. These are paired same-run results, not cross-run runner comparisons.

| rate | case | G/H/I mean ms | G/H/I p99.9 ms | G/H/I deadline misses |
|---|---:|---:|---:|---:|
| 48000 | 44 | 2.4115 / 2.2025 / 2.2022 | 4.2263 / 2.7872 / 3.2142 | 91 / 16 / 19 |
| 48000 | 46 | 2.3115 / 2.0664 / 2.0679 | 4.1276 / 3.0083 / 3.4026 | 165 / 17 / 20 |
| 48000 | 47 | 2.4452 / 2.2476 / 2.2403 | 3.1032 / 3.1235 / 2.8069 | 67 / 23 / 19 |
| 48000 | 48 | 2.5906 / 2.3948 / 2.3878 | 3.6546 / 4.0635 / 3.4674 | 965 / 73 / 46 |
| 48000 | 49 | 2.5934 / 2.4018 / 2.3906 | 3.6272 / 3.2311 / 2.8946 | 931 / 55 / 26 |
| 48000 | 50 | 2.5876 / 2.3893 / 2.3890 | 3.1745 / 2.9797 / 3.3465 | 946 / 45 / 41 |
| 48000 | 51 | 2.8958 / 2.7212 / 2.5799 | 4.8340 / 3.9107 / 3.1202 | 4314 / 4314 / 946 |
| 48000 | 52 | 3.0754 / 2.8938 / 2.9105 | 4.6849 / 4.2596 / 3.4427 | 4317 / 4314 / 4314 |
| 48000 | 53 | 2.7495 / 2.5608 / 2.4309 | 3.5340 / 3.3953 / 2.9924 | 4314 / 468 / 49 |
| 96000 | 44 | 4.6487 / 4.1890 / 4.2231 | 6.3708 / 5.9084 / 5.9754 | 4408 / 4406 / 4407 |
| 96000 | 46 | 4.3082 / 3.9279 / 3.9400 | 5.2324 / 5.9359 / 5.0235 | 4406 / 4408 / 4406 |
| 96000 | 47 | 4.7487 / 4.2771 / 4.2978 | 7.3307 / 5.1862 / 6.0020 | 4409 / 4406 / 4406 |
| 96000 | 48 | 5.0421 / 4.5769 / 4.5841 | 7.1318 / 5.6744 / 6.0445 | 4409 / 4407 / 4408 |
| 96000 | 49 | 5.0821 / 4.5813 / 4.6035 | 7.7827 / 5.4052 / 6.3258 | 4409 / 4408 / 4408 |
| 96000 | 50 | 5.0679 / 4.5890 / 4.5704 | 6.3988 / 6.7367 / 6.1831 | 4409 / 4408 / 4407 |
| 96000 | 51 | 5.7578 / 5.2216 / 4.9406 | 9.3667 / 6.0045 / 6.3675 | 4409 / 4414 / 4408 |
| 96000 | 52 | 6.1021 / 5.6036 / 5.5944 | 8.0031 / 6.8924 / 7.3908 | 4412 / 4408 / 4408 |
| 96000 | 53 | 5.4126 / 4.9639 / 4.6769 | 8.7988 / 6.2683 / 6.1833 | 4409 / 4409 / 4408 |

Cases 51 and 53 each at48k prove actual 1,640,912 used decay, 5,128,752 omitted decay, 4,490,240 used release and 2,279,424 omitted release; counts exactly doubled at96k. 51 exercises musical-tail release and53 curved release. Existing case52 target5 fallback remains measurably the most expensive 48/96 I case; exactly 4314/4408 missed and 48k p99.9 3.4427ms. The whole-callback and count results justify isolating target5, which is consumed solely in the existing downstream local saturation, rather than skipping saturation or any tails. At96k even the light case46 I remains 3.9400ms mean, so narrow field work cannot resolve the whole-engine deficit, nor do the clocks demonstrate thread CPU or scheduler explanation. Prior runner family differed; do not compare absolute time across runs as an optimisation.

Production remains 4x, unchanged source; no original full release regression or 119 audit repeated in this narrow CI-only experiment. Same delayed aggregate source (extra32 source samples not integrated, host109/157); age/control/latency and broad FM/scan/nonlinear quality, DAW/multi-instance/listening still unresolved. No packaging or release.
