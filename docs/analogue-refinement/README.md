# Analogue sound refinement

6 December 2026. Development work following `19942fb`; installer remains held.

The request is for 500 positive changes and an exceptional analogue-style sound. This stage makes specific engine changes; verification scenarios are not counted as implemented improvements. No claim that an arbitrary count or automated tests establish the best-sounding commercial instrument.

## Implemented changes

1. Preserve double-precision integrator state in the nonlinear ladder, improving quiet-signal accuracy at high internal rates.
2. Solve ladder feedback with double intermediates and a tighter residual threshold while retaining its bounded Newton/bisection loop.
3. Preserve double integrator state and feedback calculations in the acid filter, retaining its authored third/fourth-pole character.
4. Retain double frequency coefficients into both nonlinear filters instead of narrowing them at the call boundary.
5. Preserve double integrators and arithmetic in the original low/high/band-pass state-variable filters, including both cascaded stages and stereo side paths.
6. Compute the original SVF tuning coefficient in double precision at the actual 4× internal rate.
7. Preserve double state and coefficients in the analogue DC-removal path; its existing physical corner remains unchanged.
8. Give held-envelope sustain adjustments a physical one-millisecond slew across sample rates. Cache the coefficient when the rate changes, avoiding per-sample exponentials in the sustain stage.
9. Extend the existing Clean VCO option to the harmonic-rich original waveform families and 303 families.
10. Apply that quality setting to scanned frames of the basic families, with frequency-dependent tables and smooth mip/frame interpolation.
11. Cover the full generated table spectrum with nine mip levels and guard frequencies at or beyond Nyquist. Raw legacy reads keep their original paths when Clean VCO is disabled.
12. Avoid adding a discontinuity correction to scanned basic frames that have already been bandlimited; base saw/pulse BLEP treatment remains available.
13. Prepare the shared FFT mipmaps in processor construction, moving their first-use allocation and transforms out of the audio callback.

No parameters were added. User presets, factory assets and the embedded SpaceStack DSP algorithms were not rewritten. The quality option now affects more existing oscillator shapes, so enabled patches can sound different at high pitch. Wider precision and expanded quality tables have CPU/memory costs that need real host testing.

## Evidence

`AnaloguePrecisionCore.cpp` compares quiet filter response with the analytic small-signal limit, checks low-cutoff SVF response against its bilinear transfer function, checks physical sustain timing at seven rates and checks release from an interrupted attack. A frozen `19942fb` implementation provides the prior precision reference. Extremely low-level comparisons are numerical robustness evidence, not a claim of dramatic audible differences at those levels.

`AnalogueWaveProbe.cpp` uses the actual instrument waveform implementation to measure non-harmonic foldback and low-fundamental retention. It covers all generated waveform families at three scan positions, apart from base simple waves that retain their separate BLEP path. The full native audio audit freshly exercises all 300 installed presets plus 200 sampler, bass, acid, lead, glide and analogue scenarios.

Measured results and exact source/binary fingerprints are recorded after verification. These are technical tests, not 500 human listening approvals or a matched Serum/Diva/Spire comparison. Physical Windows/FL Studio performance and final listening approval remain pending.

## Measured waveform result

The actual waveform probe passed **149 waveform/scan scenarios**. Of those, 27 older-family high-pitch comparisons had enough measurable foldback for a meaningful ratio. Their worst cleaned/raw unwanted-energy ratio was **0.0000394** (at least 44 dB reduction in that probe). The largest low-fundamental change was **0.00000183 dB**. This is an oscillator-table test at specific coherent frequencies, before the complete voice/FX/downsampling chain; it does not describe every warp, pitch or performance.

The precision suite passed 86 cases, including the sanitizer run. Its worst SVF magnitude error against the analytic response was 0.0000284%; worst sustain time-response absolute error was 0.000000155. The small-signal ladder case that the old absolute stopping threshold muted is retained in the frozen-reference comparison.

The generated mip bank contains 51 waveform families × 17 positions = 867 frames. Expanding it from the earlier 15-family/7-level layout to 51 families/9 levels adds approximately 11.8 MiB of shared table memory per process. The first measured cold processor construction took 744 ms on this cloud machine; this is not a portable startup or real-time CPU benchmark. The tables are prepared before the first audio callback and shared by subsequent instances in the same process.

## Final verification

- All 500 fresh native audio scenarios passed: 300 installed factory sounds and 200 targeted sampler/bass/acid/lead/glide/analogue scenarios. No prior-pass audio results were reused.
- Highest measured 4× reconstructed peak: −0.608 dBTP. Largest absolute authoring-phrase loudness change from the prior 4× implementation: 0.0633 LU. No additional preset gain bake was justified.
- 14 selected native regressions passed. Four final core checks passed, including two overlapping rechecks plus the new precision and waveform probes. The updated 500-point unison/filter core also passed.
- All 10,532 host parameter records and all 16 original SpaceStack DSP/helper fingerprints matched. Installed preset assets and settings were preserved.
- The existing Ion Wire repeated-note flag is its intentional rhythmic gate, documented in the earlier sound findings. The screen found no new similarity candidates; it does not certify perceived uniqueness.
- Final Linux VST3 and standalone targets built. Installer/public build delivery remains held.

Run `python scripts/sound-quality/validate-analogue.py <native-parameter-inventory.json> <final-products.log>` to validate the evidence and create `VALIDATION.json`, including exact source/product/evidence hashes. This stage contains 13 documented implementation refinements. The requested count of 500 separate changes has not been completed; the 500 audio scenarios describe verification coverage.
