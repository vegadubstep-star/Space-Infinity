# Existing-feature sound and arrangement polish

This source iteration follows the verified 0.9.8 build. It changes the arrangement of existing controls and corrects the existing single-voice Width path. It adds no host parameters, synthesis engines or effect modules.

## Arrangement

- Orbital Trance is on the left; the Infinity mark and its level illumination occupy the central header, fitted between Source and Program Memory.

- Global output, peak readout and clipping meter stay together in the upper toolbar on Main, FX and Gate.
- Filter controls share equal-height cells: Cutoff, Resonance and Input Drive, followed by Character and Saturation. These labels distinguish filter input gain from output saturation.
- A/B Balance sits beside Portamento and Osc Melt when the wide layout has its performance dock. Compact layouts retain the filter-side fallback.
- Sample gain, looping, direction and clean import sit beside Sample Loop & Texture. The performance macro area remains dedicated to performance controls.
- Sample and grain octave controls have visible labels. The filter envelope remains aligned with the amp envelope and LFOs.
- Hit tests check that the workbench does not cover A/B Balance or Sample Gain. Global output position is checked across all pages.

## Sound

The single-voice stereo offset now uses the same anti-alias correction as its main oscillator. Previously, Width combined a corrected carrier with a raw discontinuous offset tap. Width also now works with a single voice and one stack in manual unison mode. Width at zero preserves the existing mono path; multivoice panning remains unchanged.

A spectral regression measures non-harmonic energy in the actual host-rate stereo difference signal for a held 3520 Hz saw and pulse. Both manual and legacy unison modes are checked. This is an objective artifact test, not a claim that every waveform or preset has been judged by listening.

The authoring review identifies 31 active factory defaults with an affected Width path from the previous 300-preset parameter snapshots. Each receives default, dense-chord/macro-stress, Open-half and Open-full renders. Fresh scoped evidence is in `VALIDATION.json` and `NATIVE_MEASUREMENTS.json.gz`. Existing factory files, sample audio, preset references and parameter IDs are preserved.

Phase-offset Width can change perceived stereo loudness. The report records each preset's level change alongside its measured peak. No new full-bank loudness audit is claimed for this iteration.

## Delivery status

The Windows installer previously verified at source `88453eca274ce2c6853b58c56929d45e3de705ae` predates these changes. Current validation in this folder is native Linux source validation; these edits have not been packaged into that installer.
