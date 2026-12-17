# 0.9.23 premium factory and motion revision

Factory bundle: `native-vst3/Presets/Space-Infinity-Factory-Batch.zip`.
The same bundle can be imported from BANK or staged in the VST3 Contents/Resources by CMake.
Do not overwrite that resource with the old 0.9.22 bank when packaging Setup. Keep the version and bank minimum version together.
The ZIP has 119 stable factory IDs, 9 audition MIDI files, a per-patch CSV, and a validation report.
The generator in scripts/build_premium_factory.py accepts the research bank and the original 0.9.22 Windows package. Its output preserves the supplied patch states except engineMode and the new signatureVoicing parameter; SHA256 lineage ensures the existing loader only replaces known unedited factory states and backs them up.
All 119 enable the signature sound rather than relying on global defaults. 81 previously Digital patches now use Analogue; those patches had no active analogue lab or character settings, so they do not accidentally enable a dormant colour profile. Strength varies with existing category, unison, resonance, drive and warp; tap counts and gains are unchanged.
The 0.9.23 minimum prevents earlier released builds from silently ignoring the new parameter.

## Motion kernel
1.54 million coefficient comparisons over 44.1/48/96/192/384 kHz, 7 modes and stereo on/off, including anchor jumps, held cutoff, active/bypass switching. Maximum absolute errors vs double precision reference: tangent 3.55e-15; acid 2.22e-15; float one-pole 0. Legacy formulas are preserved verbatim when Signature is off.
On the local optimized standalone microbenchmark, moving-filter coefficient calculation time fell about 22% for mode 0, 70% for 1, 68% for 4 and 63% for 6. These are kernel measurements, not host, preset, or whole-synth CPU reductions. No native JUCE build was available for this run.

## Release gates
- Build Release 0.9.23 VST3, confirm Resources/Space-Infinity-Factory-Batch.zip is the new manifest (minimum_version=0.9.23).
- Run SpaceInfinityPremiumFilterMotionCore and prior core and smoke tests.
- Build the opt-in `SpaceInfinityPremiumFactoryAudit` target (Sound Audit with collection-premium-dry). It loads all 119 factory states via the real import and preset loader, verifies active signature/Analogue/oscillator synth, empties the FX rack and bypasses traditional FX, then measures three registers and suitable chords. It detects nonfinite output, clipping, reconstructed clipping, and silent mid note; reports timing, correlation, DC, spectra, RMS and peaks.
- Check all review flags, compare with the previous research bank at matched dry levels, and audition original MIDI patterns at 140–170 BPM. Assess bass center, transient definition, acid response and ensemble weight; compare wet/dry and macro effects. Only modify gain, filters or envelopes after listening and measuring.
- In FL Studio profile same hardware and sample rates 44.1/48/96 kHz, buffer sizes 64/128/256/512, 1, 4, 8, 16-note scenarios; verify preset switching, old project recall, and edited factory-preset protection.
- Do not claim track-ready playback or FL Studio CPU improvements until these gates are passed.
