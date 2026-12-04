# Main interface layout redesign

The interface uses a 1280 × 800 instrument layout, scaled as a whole. Interactive resizing preserves its 1.6 aspect ratio. If a DAW restores a differently shaped window, the instrument is centred without stretching individual panels; pointer and popup coordinates use the same transform.

The layout follows the sound-design workflow:

| Area | Existing controls |
| --- | --- |
| Upper left and centre | Two equal oscillator/source panels, waveform selection and oscillator controls |
| Upper right | Filter response and tone controls, input drive, character and saturation, routing, noise and sub |
| Middle left | Equal-width Amp Envelope, LFO 1 and LFO 2 panels |
| Middle right | Filter Envelope, aligned beneath the filter, with a graph matching the amp graph |
| Lower strip | Performance macros, voicing, glide, A/B balance, oscillator melt and existing performance tools |
| Bottom | Pitch wheel and independent limits beside the playable keyboard |
| Header | Orbital Trance on the left, Infinity in the centre, source/preset selection and global output |

Performance macros are arranged horizontally. MORE reveals the existing additional macros in the same strip. Expanded LFO editors retain their editing hints; main-page editors focus on their curves, assignments and timing.

Sampler gain, loop selection and playback direction remain beside the sample's loop/texture controls. Sample sources can be changed through automation without needing a window resize to arrange their controls.

## Review and validation

`Main.png`, `Sampler.png` and `Compact.png` are actual native component captures. Main and sampler captures use demonstration settings. The compact image is a workflow-test state, not a factory preset advertisement. Normal and compact captures were visually inspected; FX and Gate host views were also inspected.

All 11 focused native checks passed on the 1024 × 768 test desktop, exercising multiple editor sizes: StudioWorkflow, SoundUsability, SamplerHybrid, SoundCharacter, HardwareUI, OscillatorWorkflow, PitchTravel, ChorusMelt, ModulationWorkflow, NoiseModes and DualLFO. The full log and source/image hashes are retained here.

This redesign changes UI arrangement and coordinate handling. The processor source and factory presets match the previously verified sound-polish commit `47f69b9`; its 33 broad regressions and 124 scoped sound renders remain documented in `docs/sound-polish`.

These are source previews. The earlier Windows 0.9.8 installer predates this redesign; no updated Windows installer or public release has been produced for this iteration.
