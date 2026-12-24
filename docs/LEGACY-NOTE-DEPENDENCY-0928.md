# Intermediate-rate evidence and full-rate note dependency candidate — 0.9.28

## Verified Windows result

Run 51599176093, job 159483377216, parent b2dadbe7a6d6b052d2603cfa9148bfa4fd600e01; artifact 17775560824, 105,311,529 bytes, SHA-256 2e8fa42bde77ac53844b365253c5f541f84c58833e290d47d11b5b6b043bc75c. Download, checksum and ZIP CRC verified. Windows Server 2022 AMD64 Family 25 Model 17 Stepping 1. Native build and complete explicit QA comparison succeeded; this unchanged-DSP research job deliberately skipped duplicate full CTest/factory runs, not a release pass. No DSP or default had changed.

Same original legacy renderer 4x/2x/2x/4x (guarded LOD OFF both), 33 cases × 44,037 callbacks each. Full requested taps and 24 active including 16 released, zero tracked allocations/deletes. Equal-case mean per pass 4.291928/2.282889/2.291182/4.271620 ms; misses 27,651/16,959/17,072/27,611. Paired mean 4.281774 -> 2.287036 ms (46.59% lower); misses 55,262 -> 34,031 of 88,074; zero-miss cases 7 -> 18 of 33, p99.9 half-deadline cases 3 -> 7, maximum 19.908 -> 11.0184 ms. No-MIDI full 24 active/16 released misses 46,782 -> 32,623. 224 exact trace group rows with same case/pass/active/released/MIDI median wall and raw cycles; raw cycles are not thread CPU and no scheduler explanation is established.

| Workload | 4x mean / p99.9 ms / misses | 2x mean / p99.9 ms / misses |
|---|---:|---:|
| 23 saw | 3.8598 / 6.0379 / 4406 | 2.0641 / 2.5521 / 3 |
| 23 shape37 | 5.5679 / 7.9800 / 4408 | 2.9530 / 3.3526 / 4314 |
| high saw 37 | 3.9672 / 4.5787 / 4406 | 2.1965 / 2.6834 / 4 |
| high raw pulse 38 | 4.1523 / 4.8016 / 4406 | 2.1569 / 3.5668 / 29 |
| high raw triangle 39 | 5.1381 / 8.0000 / 4408 | 2.6517 / 4.4645 / 3048 |
| moving triangle 40 | 5.7389 / 9.1880 / 4408 | 2.9394 / 3.6800 / 4314 |
| dual scan/detune 41 | 9.7521 / 11.8725 / 4500 | 5.3845 / 8.6995 / 4408 |
| plus attack 42 | 9.5983 / 12.5590 / 4500 | 5.2966 / 6.6528 / 4409 |
| plus cutoff 43 | 10.2150 / 15.0432 / 4500 | 5.6065 / 7.2750 / 4408 |
| mirror/PWM 44 | 11.2676 / 12.7171 / 4500 | 5.7057 / 8.5316 / 4408 |
| FM/subFM 45 | 11.8224 / 15.4799 / 4500 | 6.0861 / 8.8327 / 4408 |
| 48k512 16note8tap | 15.6808 / 17.6723 / 96 | 8.2518 / 8.7759 / 0 |
| 96k256 16note16tap | 5.4998 / 5.8945 / 188 | 2.9529 / 3.7929 / 188 |

Deadline 2.66667 ms except 48k512 (10.66667). 2x still fails most moving full overlap, and **is not a sound-equivalent substitute**. Actual 292 stress/tone metrics / 146 paired: level, mono, stereo and 2–8k review thresholds no flags; 29 body-band flags, 1 upper-band flag. Low floor differences require interpretation, not audible degradation or pass. Actual 336 stationary warp/nonlinear measurements and 20,128 harmonic rows. At 48k A5 clean saw FM nonharmonic -55.34 dB 2x / -72.62 4x / -82.38 96k-host4x; clean shape37 FM -73.96 / -95.02 / -103.33. Clean saw mirror -48.97 / -55.03 / -61.09; 8–16k -20.02 / -15.25 / -14.70. PWM -48.39 / -55.04 / -60.54 and upper band -16.30 / -13.80 / -13.35. Raw saw FM -16.36 / -22.62 / -28.50. Clean shape37 nonlinear probe 5 -100.94 / -104.61 / -107.24. 96k2x approximately matches 48k4x in these common-band stationary examples (same internal rate, different host and decimator). Spectral residual not complete alias decomposition, reference not ground truth; no listening. **Keep original 4x production.** A future selective high-rate design must independently reproduce relevant source, warp and nonlinear behavior, not simply switch rates. Archived actual reports, metric CSV, compressed harmonic and JSON and matched groups; raw WAVs and callback traces in the verified artifact.

## Next exact full-rate experiment

New explicit QA-only full 4x partial dependency proof, not a default/user parameter. Profile previously isolated substantial non-stack costs in 41–45, in particular case43 cutoff. Guarded legacy LOD stays ON both modes. Allow previously native-only proof for detune (2), scan (23) and attack (4), and separate cutoff (1) and warp amount A/B (26,27) dependencies for this new full-rate candidate. All configured nonzero other targets fail closed. Keep per-note detune, scan, attack when used, cutoff (never shared when local cutoff present), warp, LFO state, actual phase and all taps/tails. Avoid redundant grouped local controls only when the partial proof already shares them. Precompute exact existing note kinetics packet using same proven stable inputs; no change to sample/time-rate or envelope update granularity. Local cutoff's exponent may reuse a cohort result only when the original float exponent is exactly equal; local cache semantics retained, no smoothing/interpolation or quantization. Each filter coefficient and filter state still owned by its note. Production/default and native research unchanged.

Local actual C++ standalone 1M original exact cached exp2 tests and additional 1M 24-note moving/cohort tests + signed zero/nonfinite passed GCC -O3 -ffp-contract=off. Python syntax checked; no actual native compile, timing or PCM result yet. Full same-binary 4x guarded baseline/dependency/dependency/baseline 33 cases, 146 stress/tone + 168 stationary PCM exact gates (same format/frame count and digest). Separate counted pass excluded from timing: prove shared control frames and prepared note visits in cases41–45, local cutoff frames in43, log exact cohort hits and original vector warp counts. Full 108 CTests incl extended exact cache test and 119 original factory audit with explicit dependency QA default ON; ordinary production OFF. Timing and all gates still mandatory; likely not by itself sufficient to close multi-fold budget deficit. No final installer, no Mac runner, no actual DAW or subjective validation.
