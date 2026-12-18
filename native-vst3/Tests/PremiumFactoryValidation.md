# 0.9.24 Trance Sound Revision

The checked-in 0.9.23 bank is the input to `scripts/revoice_factory_0924.py`. The Windows preview and CMake configure generate and verify the new bank in place. Stable IDs, original MIDI, custom waves and previous SHA256 lineage are retained. All 119 states are revised, including 26 distinct pad recipes. The rack state is decoded, adjusted in physical units and re-encoded with matching outer host parameters.

## Design rationale and references

- Sub follows the common amp envelope; a 4 ms smoothed gain stage prevents switch discontinuities. Restrained sub-source odd harmonic adds translation on smaller monitors, with separate pre-filter carrier voltage reserve. No clipping-based loudness boost.
- A cheap monotone polynomial amp release replaces the expensive curved envelope for Signature timed releases; captures current VCA, refreshes timing at control rate, ends smoothly, and uses a raised tolerance only for quiet Signature ladder tails. Pressure fades only released voices; long pad work budget is reduced.
- Subtractive pads use purpose-distinct wave pairs, octave relationships, PWM, subtle FM, slow modulation, filter envelopes and independent FX choices. Low cut and controlled pre-delay/decay preserve mix clarity. No increase in aggregate configured taps.
- Macro/LFO depth boxes are contextual, with modulation rings retained as affordances.

References: Gordon Reid, Sound On Sound [PWM and String Sounds](https://www.soundonsound.com/techniques/synthesizing-strings-pwm-string-sounds); Sound On Sound [Optimising Reverb Treatments](https://www.soundonsound.com/techniques/how-optimise-your-reverb-treatments); [Creating Depth](https://www.soundonsound.com/techniques/creating-sense-depth-your-mix); [EarLevel envelope design](https://www.earlevel.com/main/2013/06/02/envelope-generators-adsr-part-3/); [JUCE ADSR](https://docs.juce.com/master/classjuce_1_1ADSR.html). These informed original recipes rather than copying proprietary presets.

## Required gates
- Full Windows regression set (including new MusicalTailCore and enhanced real host sub test).
- Installer fresh install, upgrade, uninstall and user file retention.
- All 119 real VST3 factory audit dry register/chord checks plus wet mid-note safety/finite/non-silent checks.
- FL Studio manual audition and CPU profile remains a separate requirement; do not infer listening quality or real-world host performance from state and native tests.

## Prior revision (historical)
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
