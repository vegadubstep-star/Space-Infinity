# Noise and sub beside the filter

Noise and sub now occupy two compact rows beneath the filter envelope in the
right-hand Main-page column. The top header no longer contains noise controls,
and the sub no longer occupies the performance column. Noise keeps its type,
playback mode and level; sub keeps enable, waveform, octave, pan and level.
No DSP parameters or preset values changed.

The filter envelope uses a compact header and a single row of knobs, with
shorter millisecond readouts at small sizes. The sub octave buttons retain
usable widths. Both source rows hide on FX and Gate pages. In sampler mode,
the sub group remains visible but is disabled until + OSC B enables the
oscillator layer that renders the sub.

Actual current component captures are in the cyan previews directory. Native
HardwareUI, NoiseModes, PitchTravel, ModulationWorkflow and SamplerHybrid checks
cover bounds across five sizes, page visibility, sampler switching, noise
behaviour, pitch travel and envelope graph editing. Installer/release stays on
hold.

Final result: all five targeted native checks passed.

```text
Test project /workspace/work/native-design/native-vst3/build-linux
    Start  3: SpaceInfinitySamplerHybrid
1/5 Test  #3: SpaceInfinitySamplerHybrid ........   Passed    9.10 sec
    Start 13: SpaceInfinityHardwareUI
2/5 Test #13: SpaceInfinityHardwareUI ...........   Passed    4.77 sec
    Start 18: SpaceInfinityPitchTravel
3/5 Test #18: SpaceInfinityPitchTravel ..........   Passed    1.50 sec
    Start 20: SpaceInfinityModulationWorkflow
4/5 Test #20: SpaceInfinityModulationWorkflow ...   Passed    1.14 sec
    Start 21: SpaceInfinityNoiseModes
5/5 Test #21: SpaceInfinityNoiseModes ...........   Passed    3.99 sec

100% tests passed out of 5

Total Test time (real) =  20.50 sec
```

Latest requested sizing update: the filter envelope now copies the LFO panel
width and height at every tested window size. Noise and sub are in a narrow
column beside it within the filter section. This supersedes the earlier
under-envelope row placement described above.

Final 0.9.5 layout supersedes the sidebar variant: noise and sub are at the
bottom of the upper filter section. The envelope below has LFO height, a
full-width knob row, and a visualiser matching the amp display. See FILTER_LAYOUT_095.md.
