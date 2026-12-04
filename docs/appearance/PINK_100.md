# INFINITY — 100 pink hardware refinements

Presentation-only pass. These are 100 visible surface/control treatments, implemented through shared rendering and component styling. They do not add audio parameters or change DSP, presets, timing or routing. Control positions are retained except for the sampler/performance clearance corrections documented below. The original Orbital Trance image and proportions remain intact; the native renderer uses its alpha mask for the platinum treatment.

## Chassis and materials

Rendering: `HardwareTheme.h / VisualStyle.h`.

1. Warm charcoal chassis gradient.
2. Richer graphite header metal.
3. Directional module-surface shading.
4. Distinct graphite material variants.
5. Slightly more tactile cached micrograin.
6. Machined rail reflection crests.
7. Black inner edges on rack rails.
8. Extra machined inner rings on screws.
9. Restrained pink fascia seam.
10. Double recessed logo-plate edges.

## Panels and rack construction

Rendering: `HardwareTheme.h / StudioRack.cpp / SamplerControls.h`.

11. Fine upper panel bevel.
12. Soft side contact edge.
13. Dark lower panel seam.
14. Layered module contact shadows.
15. Engraved-style module header separation.
16. Satin finish on FX output rails.
17. Hardware finish on sample loop/texture panel.
18. Hardware finish on granular blend panel.
19. Warmer navigation plate finish.
20. Neutral graphite source-panel surfaces.

## Rotary hardware

Rendering: `HardwareTheme.cpp / HardwareTheme.h`.

21. Rounder dark knob dome shading.
22. More defined knob centre reflection.
23. Deeper cylindrical skirt contact shadow.
24. Soft crown-edge specular highlight.
25. Fine reflection arc on silver primary knobs.
26. Warm platinum glint on machined caps.
27. Subtle inner hairline on dark knob faces.
28. Clearer major engraved scale ticks.
29. Finer minor scale marks.
30. Brighter ivory pointers against dark knob faces.

## Parameter light and modulation

Rendering: `HardwareTheme.h / WorkflowControls.h`.

31. Rose-pink parameter arcs.
32. Soft underglow behind active arcs.
33. Tiny pale illuminated arc endpoints.
34. Stronger arc light during hover/drag.
35. Pink modulation range rings.
36. Blush treatment for negative modulation amounts.
37. Subtle light around modulation handles.
38. Pale pink modulation handle bezels.
39. Pink signed amount readouts during editing.
40. Pink outlines on modulation drop targets.

## Switches and navigation

Rendering: `HardwareTheme.h`.

41. Pink reflected light inside active buttons.
42. Crisp pink active-button underlines.
43. Rose reflection on enabled switch bevels.
44. Inset shadow on pressed buttons.
45. Two-stage LED lamp glow.
46. Saturated pink LED lamp centres.
47. Pale pinpoint LED reflections.
48. Warm unlit LED lenses.
49. Warm scrollbar thumbs with pink interaction states.
50. Dark rose selection inside popup menus.

## Embedded displays

Rendering: `HardwareTheme.h`.

51. Warmer smoked-glass display wells.
52. Faint upper glass sheen.
53. Warm graphite display bezels.
54. Contact shadow on left display edges.
55. Fine lower glass reflection.
56. Pink numerical parameter readouts.
57. Pink keyboard-focus outlines.
58. Rose text-selection fill.
59. Pink text insertion carets.
60. Pink selector arrows.

## Oscillators and envelopes

Rendering: `PluginEditor.cpp / EnvelopeControls.h`.

61. Pink OSC 1 foreground trace.
62. Pink OSC 2 foreground trace.
63. Dim rose wavetable depth frames.
64. Subtle fill beneath the selected wavetable frame.
65. Warmer wavetable-frame captions.
66. Soft glow behind amp-envelope curves.
67. Matching glow behind filter-envelope curves.
68. Rose hold-stage shading.
69. Blush decay-stage shading.
70. Dark node bezels with pale envelope handles.

## LFOs and sample display

Rendering: `MainWorkbench.h / SamplerDisplay.h / GraphReadout.h`.

71. Pink LFO 1 signal trace.
72. Matching LFO 2 signal trace.
73. Vertical fade beneath LFO curves.
74. Dark bezels around LFO nodes.
75. Pink curve-bend handles.
76. Rose LFO/gate playback cursor.
77. Warmer timing/readout captions.
78. Pink loaded-sample waveform.
79. Rose sample-region selection wash.
80. Pale pink sample-loop boundaries.

## FX and signal visualisation

Rendering: `SamplerDisplay.h / FilterDisplay.h / StudioRack.cpp / GateBlockEditor.h`.

81. Pink sample playhead.
82. Pink live-output waveform.
83. Rose-to-blush filter-response trace.
84. Pink distortion transfer curve.
85. Pink delay/filter response area.
86. Pink convolution impulse display.
87. Pink compressor band meters.
88. Pink FX output LED segments.
89. Pink continuous gate curve.
90. Rose stereo trance-gate blocks with pale caps.

## Identity, playing and browsing

Rendering: `FrequencySplitter.h / HardwareTheme.h / PluginEditor.cpp / LogoArtwork.h / PresetPanel.h`.

91. Rose frequency-split selection wash.
92. Pink crossover handles.
93. Pink pitch-wheel light with subtle halo.
94. Pink played-key illumination.
95. Soft rose keyboard hover indication.
96. Platinum INFINITY wordmark with fine reflective transition.
97. Pink/blush audio-reactive logo illumination.
98. Neutral platinum Orbital Trance mark using the original image mask.
99. Rose selected-preset gradient and precise side index.
100. Quiet alternating browser rows and stronger selected-name typography.

## Verification

The screenshot audit also found sampler tools crowding the performance macros. More now lives in the performance header; Import Clean, Sample Gain and loop controls have their own clear rows beneath the macros. Native screenshots and UI regression results are recorded after the final build. Pink replaces signal cyan/teal; amber headroom and red clipping remain distinct status colours. All lighting stays on the GUI thread; static texture, fonts and reflection maps remain cached.

The separate Space Stack DSP source is still pending from the owner. This visual pass proceeds independently; installer delivery remains held for that integration.

Final evidence: 43 native section captures, five focused UI/workflow checks passed, post-polish hardware layout check passed, all 1,248 parameter definitions and Init values unchanged, DSP/preset source diff empty. Native VST3 build completed successfully. See PINK_100_AUDIT.json and PINK_100_UI_TESTS.txt.
