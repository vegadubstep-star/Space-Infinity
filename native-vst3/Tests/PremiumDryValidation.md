# Infinity: premium dry-engine validation

## Change and compatibility

- Signature voicing now tracks the actual fundamental before drift, including oscillator octave, tune, glide and pitch bend. The existing three integrators interpolate rate-calibrated coefficients between low/middle/high note anchors. No added oscillator, per-sample exponential coefficient calculation, FX, oversampler or public parameter.
- Signature at zero remains a true bypass; Digital mode and original sample playback remain unaffected by that voicing.
- The existing TPT SVF shares a prepared reciprocal between stereo channels; zero-feedback ZDF and acid filters solve directly, and small analogue pitch offsets use a bounded fifth-order exponential. Large offsets retain the previous library function.
- Stationary unison width compensation is prepared per block; moving modulation remains audio-rate. Fully disabled, settled, unwatched FX no longer scan the identical dry block for meters. Scopes and transitions remain active where applicable.
- Production stays at 4x oversampling. Voice count, unison count, filter types and parameter IDs are unchanged.
- Dry audition must disable both the old preset effects and the embedded SpaceStack rack. Core filter/oscillator/VCA colour remains available intentionally; it is part of the synth rather than the FX rack.

## Reproducible tests

At the project root, after a native test build:

```sh
ctest --test-dir build -R "SpaceInfinity(PremiumDry|Signature|CpuStage2|CpuStage3)" --output-on-failure
```

The standalone source can also be built without JUCE:

```sh
g++ -std=c++17 -O3 native-vst3/Tests/PremiumDryCore.cpp -o premium-dry-core
./premium-dry-core
```

On the development container, compiled kernel tests exercised MIDI 24–108 at 44.1, 96, 192 and 384 kHz internal rates. Measured maximum fine-pitch error was about 0.0000011 cent; prepared SVF sweep max float output error was zero in this probe; zero-feedback ladder/acid errors were below 0.000001. The key-tracked oscillator voicing changed individual dry RMS by approximately +0.017 to +0.335 dB relative to fixed signature voicing (not an overall volume lift), with stereo-to-mono parity. Local timing is not a prediction for a VST3 host.

The native `SpaceInfinityPremiumDryHost` test exercises representative 7-tap notes at 44.1/48/96 kHz, an eight-note dual-16-tap ZDF chord, finite output, peak, release-tail settling and saved modulation depth. It reports callback ratios rather than enforcing a machine-dependent speed threshold. Run the existing CPU benchmark before and after on the **same Windows build settings and hardware** at 64/128/256/512 samples.

## Factory bank and product release gates

The sound-audit executable's existing collection curation mode now actually clears all FX. Run the new `collection-dry` mode for each installed/test bank ZIP (or prepared runtime folder):

```text
SpaceInfinitySoundAudit <output-directory> collection-dry 1 10000 <bank.zip>
```

For each patch, the report captures low/mid/high notes, applicable chords, peak, RMS, DC, mono loss, correlation, spectral distribution and measured callback time. Existing collection modes cover normal playback, macro control response, overlapping chords, and repeated-note stability. Keep original preset IDs and routing: revise only demonstrably weak or unsafe patches after level-matched listening. Do not treat the metrics as subjective certification.

Before a release:
1. Compare old/new VST3 with identical dry settings at matched loudness, including low hard-trance offbeat basses, saw/pulse leads, acid filters, high-register leads and pads. Then compare wet sounds in a 145–165 BPM mix.
2. Audit oscillator tune, warp, unison, width, cutoff/resonance, ADSR and modulation source/depth across main, FX, Gate, Arp and popups; confirm disabled or structural controls reject inappropriate modulation.
3. Review installed factory-bank dry and wet reports; listen to every patch, level-match, repair macro dead zones and remove duplicates only where the audible evidence warrants it.
4. In FL Studio: stress several instances, release overlaps, rapid preset swaps, automation, copy/paste, project save/reopen, disable/enable, and plugin closing/removal with transport both running and stopped. Measure peak callback/deadline misses at the same interface buffer and sample rate.
5. Inspect every page at normal and scaled sizes; confirm depth ring and value field are independent and that drag/drop routes recall.

The JUCE native build, Windows/FL Studio test and subjective listening are release gates, not results claimed by the standalone tests.
