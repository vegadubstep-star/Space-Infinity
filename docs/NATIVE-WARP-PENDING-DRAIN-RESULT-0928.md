# Actual old-generation drain N/Q result (2026-12-25)
 
Run [51780506591](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51780506591) job 160078631231, exact head f89c24e64920084d8a9de8aa9d0345c295764305. Windows Server 2022, AMD64 Family 25 Model 17 Stepping 1, AuthenticAMD (actual report). Checkout, injections, native compile and actual isolated N/Q/Q/N research succeeded. Full normal CTest/factory audit skipped on this CI-only experiment, no installer, no DAW. Artifact 17847397062 independently downloaded, 122879801 bytes, SHA256 aba3e2e3a78db33808466112ca6a8cdf51c8da58270825323ebeb2b24e6ffc74, all 206 ZIP members CRC pass. Independently recomputed 60 24-bit stereo PCM hashes, 135000 raw callback rows and 120 timing groups (linear percentile), matched old N/B against previous exact PCM, Q repeat exact. Separate count passes confirmed full 16x2, peak24 active incl16 released, zero tracked new/delete, exact full routes and pending source counts/energies. For each rate cases46/44/55 368 steals, 11776 preserved frames and 23552 old source packets; cases56/57/58 176 steals, 5632 frames and 11264 packets. Exactly 32 frames per steal, one reset per steal. Counts for post-drain tail 26496/12672 at 48k, doubled at 96k. Ordinary retirement pending still not restored. Cases56–58 end with zero active; 46/44/55 end24/16.

## Actual paired timings

2250 callbacks per rate/pass/case; 27000/mode/rate, deadline 2.666667 ms both. Equal-case means and misses:
 
| Rate | N mean ms | Q mean ms | N misses | Q misses | full24/16 no-MIDI N/Q | max N/Q ms |
|---|---:|---:|---:|---:|---:|---:|
|48k128|1.504583|1.504629|216|7|207/7|3.878/3.4032|
|96k256|2.824291|2.847524|21086|21110|18726/18726|7.3752/7.6103|

At 48k 46 p99.9 1.917906→1.906400, 44 2.858768→2.113462, 55 3.426754→2.379952, 56 2.021062→1.887751, 57 3.544644→2.333861, 58 2.464386→2.576430 ms. 96k p99.9 respectively 3.500870→4.524447, 4.137008→4.405132, 5.376354→5.583756, 3.398316→4.250066, 4.134362→5.196732, 4.822588→4.727727. Q mean +0.003% at 48k, +0.82% at 96k. Real misses at both rates; no claim that Q improved CPU or that scheduler was the cause of pass variation. Raw wall/cycle cohorts and single passes separately archived.

## Actual aligned signal deltas relative to same-rate native B

| Case |48k N→Q relative error dB |96k N→Q relative error dB |
|---|---:|---:|
|46 held| -26.82→-62.52 | -27.15→-73.32 |
|44 moving| -28.73→-63.87 | -29.55→-75.49 |
|55 local drive| -30.22→-64.63 | -31.28→-76.52 |
|56 lifecycle| -33.39→-72.15 | -33.62→-80.72 |
|57 lifecycle/drive| -36.15→-73.90 | -37.01→-82.55 |
|58 lifecycle/filter| -34.94→-93.17 | -40.89→-96.56 |

All 12 improved substantially after explicit 32-source-sample alignment (not a PDC claim). Max difference reduced for all; 48k moving .090114→.003917, 96k moving .076398→.000705. Aligned Q RMS differences all within .00016 dB. Max-step nearly identical to B across these cases; not a general click or hearing test. No-extra-offset comparisons remain poor and expected. Independent residual decomposition around MIDI [-2,+5]ms shows N 99.884–99.997% residual energy inside windows; Q 4.61–99.984%, Q outside-window residual -111.05 to -91.42 dB relative vs N -80.40 to -59.13. For 58, Q remaining error mostly outside those windows; others remain predominantly MIDI-local. 32-frame old drain only captures already generated corrections, not exact future symmetric tail. Native B is a useful causal legacy research comparator, NOT ideal/high-rate tonal truth. Unsupported noise, sub/sample, rapid resteal, normal retirement, global/local age and generalized automation remain. Prior 4x sound/CPU gates not passed; no production rate switch.

Complete raw artifact kept locally; archive contains actual verified timing, audio metrics, coverage, parity, windows, matched groups, native logs, compressed events/report and independent verifier. Separate source tiles research archived, no integration.
