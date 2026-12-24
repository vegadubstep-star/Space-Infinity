# 0.9.28 native stage and tonal reference diagnostics (24 December 2026)
## Completed Windows comparison
Run 51512996232, commit 94877fb371614fb9e8bbc9e07c46878b15145b7c, job 159198629768. Artifact 17741869268 downloaded; ZIP integrity and SHA256 verified: 4a38d288634097b41c29fe1a8d033919ab74857d065c9c0c080d1ef164468e40. Windows Server 2022 GenuineIntel family 6 model 207 stepping 2. 108/108 native CTests; 119/119 exact factory dry and wet audits; 1344 isolated FFT. 142 previous/adjacent HQ, scalar/wide, four/wide, corrected scalar/vector triangle and final mixed/previous WAV pairs bit identical; unchanged compact 97 and triangle 128 likewise. Full 16 taps per oscillator, 24 active including 16 releasing in overlap, no tracked allocations.
 
70,074 callbacks per mode across 29 cases, measured equal-case mean ms / wall misses:
- 4x: 3.984036 / 42602
- basic native: 1.225209 / 4331
- previous HQ: 1.297083 / 4353
- adjacent HQ: 1.303082 / 4342
- scalar compact: 2.110266 / 14099
- four-lane compact: 1.460215 / 4380
- wide compact: 1.434770 / 2154
- scalar triangle: 1.507756 / 9904
- vector triangle: 1.459638 / 2791
- final mixed: 1.449269 / 2401
 
Final 63.62% lower mean than actual 4x, only 0.71% lower than prior vector; 19/29 no misses and 10/29 half-deadline p99.9. Not releasable. Case41 (two scanned harmonic families, block detune automation and voice-local retrigger LFO, full overlap) accounts for 2349/2401 final misses: prior 2720/4500, final 2349/4500; passes 1183 and 1166 misses. Mean 2.64496 -> 2.63697ms, p99.9 4.3828 -> 3.7479ms; max 4.5621 -> 4.649ms, 2.66667ms deadline. Shape37 case23 mean 2.090565 -> 2.076435ms, p99.9 3.8286 -> 2.5904, missed 19 -> 3. Other paths vary on this host. Matched final missed callbacks relative to peers median wall 1.011x, raw cycles 1.010x, cycles/ms 1.002x; not evidence of scheduler causation. Native isolated mixed compact gains static 4.47–11.77%, scan 8.13–17.25%; not callback gains. Actual detailed timing, audio, parity, harmonic and matched miss CSVs archived alongside this document.
 
Raw triangle 400Hz fold at 48k A5 -69.8556 -> -123.906dBc (54.05dB); first six odd ratios within .111dB actual 96k-host 4x. Clean ninth/eleventh -37.4804/-40.9318dBc vs -37.3864/-40.8356 reference. 25 body flags unresolved as subjective claims, largely very low level or below fundamental. Onset and all original regression gates pass; warp, nonlinear, motion and real-world sound still not established. Production 4x unchanged.
 
## Diagnostic next step
No production DSP changed. Run a QA-only profile with the same final native mode and 29 cases in mirrored modes 0/1/2/3/3/2/1/0, 35,037 callbacks per pass. Mode 1 outer/block clocks, mode 2 rotating voice sampling, mode 3 more granular entry/LFO, controls, filter envelope/cutoff coefficients, mix, amp/release, source pitch/drift, scan/sub, modulator, stack and routing; counts sampled uniform/heterogeneous/four/scalar/other compact routes. Nested stage durations not additive, sampling and clocks perturb measurements; never use instrumented callback times as release gate. Investigate persistent case41 cost and note-level source/setup rather than another speculative edge kernel. A local eight-float-lane adjacent edge prototype had negligible saw gains and ~3% pulse regression; rejected, not integrated.
 
Separate stationary single-note controlled comparison: 84 cases each for 48k native HQ, 48k 4x and 96k 4x, clean/raw notes 57/69/81, shape0/37, plain/FM/mirror/PWM/sub-FM/nonlinear lab filters 1 and 4 with explicit engine selection. Compare common 20kHz band coherent harmonic/nominal sideband energy, nonharmonic energy (not synonymous with alias), RMS/peak/crest/stereo. Higher-rate 4x is a reference not ground truth; coincident folds not isolated; one-note stationary tests do not establish moving warp/full unison or listening equivalence. The diagnostic uses original production oscillator paths; no threshold weakening, no release claim. Injection only in diagnostic checkout; full original workflow remains the default for meaningful DSP candidates. No installer or QA delivery.
