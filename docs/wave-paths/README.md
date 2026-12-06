# Remaining oscillator and custom-wavetable sound paths

6 December 2026, following `758d14c`. Installer/public build delivery remains held.

This stage improves existing playback/import paths. It adds no host parameters and does not count verification scenarios as product changes.

## Implementation

- Extend the existing Clean VCO bandlimited playback to the base triangle. Its raw option remains available.
- Apply quality playback to triangle, narrow-pulse and rounded-saw sub choices. Existing base saw/pulse edge correction and sine playback are retained.
- Use the first-unison voice tuning for the oscillator FM modulator quality calculation, and apply base saw/pulse edge correction there when Clean VCO is enabled. This improves the source supplied to FM; it does not establish alias-free audio-rate FM/warp at every setting.
- Build an immutable nine-level playback cache for each custom wavetable, using its saved raw frames. Low-register level zero is exact. Filtered levels preserve amplitude rather than being independently peak-normalised.
- Interpolate both frame position and mip level; guard the high-frequency and end-frame boundaries. Rendering neither allocates nor performs FFTs.
- Rebuild/publish the custom cache after edits, frame addition/removal, imports and state restoration. Saved table bytes and the state format remain unchanged.
- Prepare edit caches outside the audio-visible sample lock; retain the old cache until the complete replacement is ready. Revision checks prevent a stale edit snapshot from overwriting a newer published table.
- Retire replaced caches outside that lock. Custom mip storage stays on the heap, avoiding a large new stack allocation on Windows.
- Low-pass 1024/2048-point source frames before reducing them to the instrument's 512-point format, preventing high source harmonics from folding into lower harmonics during import. Native 512-point imports retain their path.
- Suppress relative FFT residue when an imported frame has no representable retained content, while preserving quiet valid frames.
- Validate every input sample, including source positions that the former decimation path skipped. Failed imports leave the active table untouched.
- New wavetable imports enable the existing Clean VCO option. Loading older saved states preserves their stored quality setting and raw frame data.
- Give direct WT-position knob/host automation a 10 ms slew through the existing anti-click setting, for both oscillators. Modulation offsets keep their existing timing; first-block priming preserves the initial patch position and the unsmoothed option remains available.

The cache uses approximately 18 KiB per custom frame at nine levels (up to 1.125 MiB for 64 frames), in addition to the raw bank. Preparing it takes editing/loading time and additional memory. Host state loading already performs decoding/allocation; hosts should not perform these operations in a real-time audio callback.

## Verification

The waveform probe exercises all generated shapes/positions, raw versus quality custom playback, low-register sample equality, multiple mip boundaries, immutable cache ownership and 64-frame endpoints. Known WAV frames verify native 512-point fidelity and removal of source harmonics that previously folded into a 512-point frame. A malformed floating-point WAV places a non-finite value at a formerly skipped source position. Native audio checks verify edit/add/remove/state-restore cache publication.

The existing native regression and 500-scenario audio audits cover bass, sampler fidelity, acid sweeps, stereo leads, sample glide and all 300 installed factory sounds. Automated results remain separate from listening approval. Windows/FL Studio real-time performance testing is still pending.

## Final results

- 150 generated waveform/position scenarios passed, including 28 measurable alias comparisons. The worst cleaned/raw unwanted-energy ratio was 0.0000394 in that oscillator probe. Low-fundamental change was at most 0.00000183 dB.
- Nine custom-table pitch/position alias comparisons passed; their worst cleaned/raw ratio was 0.0000235. Low-register cache samples matched the raw lookup exactly in the tested positions.
- 512/1024/2048-point imports, a rejected out-of-band frame, a quiet valid frame, a non-finite source sample at a formerly skipped position, 64-frame endpoints and native edit/add/remove/save/restore playback checks passed.
- Direct WT-position step tests passed for both oscillators: onset-change RMS fell from 0.0162157 to 0.00133449 over the tested first two milliseconds, with zero settled-output difference from the unsmoothed target. This is a specific automation test, not a guarantee against every possible transient.
- All 17 selected final native regressions passed. All 500 audio scenarios were freshly rendered through the frozen sound-engine sources, including all 300 installed presets.
- Highest measured 4× reconstructed peak: −0.608 dBTP. Largest absolute preset authoring-phrase loudness change against `758d14c`: 0.07655 LU. The existing gain calibration was retained.
- All 10,532 host parameter records, all 16 original SpaceStack DSP/helper fingerprints, and installed preset/sample definitions were preserved. The existing Ion Wire repeated-note flag remains its intentional rhythmic gate. No new similarity candidates were found by the numerical screen.
- Final Linux VST3 and standalone builds completed. A transient executor disconnect did not stop the running checks; completed results were preserved. Windows/FL Studio performance and human listening approval remain pending.

Run `python scripts/sound-quality/validate-wave-paths.py <parameter-inventory.json> <final-build.log>` to validate the final evidence and write source/product/evidence fingerprints. This stage documents 13 implementation refinements; the requested 500 separate changes are not complete. Installer and public build delivery remain held.
