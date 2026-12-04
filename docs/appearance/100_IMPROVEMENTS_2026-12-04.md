# Infinity — 100 improvements, 4 December 2026

Implementation record. Entries include individual panel corrections and musical control guidance as well as new editing features. Sound parameter identities, host ranges and factory sound files remain compatible.

## Layout, materials and identity

1. Correct the radius/diameter mismatch in the shared native hardware renderer.
2. Reduce oscillator A knob artwork to fit its existing cells.
3. Reduce oscillator B knob artwork to fit its existing cells.
4. Restore clearance around the filter control labels and values.
5. Restore clearance between the performance macro knobs.
6. Keep amp-envelope knob artwork inside its stage cells.
7. Keep filter-envelope knob artwork inside its stage cells.
8. Keep sample-loop controls inside their compact cells.
9. Keep granular controls inside their compact cells.
10. Keep sub pan and level artwork inside their compact cells.
11. Adapt knob radii to the actual available width and height at smaller editor sizes.
12. Give primary cutoff/drive controls a restrained larger radius without exceeding their cells.
13. Align modulation-ring painting with the corrected knob radius.
14. Align modulation-ring hit testing with the corrected knob radius.
15. Integrate the requested silver/crimson infinity badge into the real native header.
16. Preserve the badge’s full-colour brushed-metal detail instead of recolouring a brightness mask.
17. Fit the full badge using transparent artwork bounds and a safe inset.
18. Use a restrained white reactive highlight that preserves the badge’s crimson faces.

## Precise control editing

19. Enable keyboard focus for native parameter controls.
20. Draw a visible keyboard-focus outline around rotary controls.
21. Allow arrow-key adjustments along each control’s musical travel curve.
22. Add Shift-arrow adjustments at one tenth the normal travel.
23. Add Page Up/Down adjustments for larger changes.
24. Add Home/End access to the control endpoints.
25. Guarantee at least one interval of movement on discrete controls.
26. Open numeric entry with Enter.
27. Reset to the actual host parameter default with Delete/Backspace.
28. Copy the formatted control value with Ctrl/Cmd+C.
29. Paste a formatted control value with Ctrl/Cmd+V, clamped to its range.
30. Wrap keyboard and paste edits in balanced host gestures, including the control’s drag callbacks.
31. Add Type value, Copy value and Paste value to the parameter context menu.
32. Keep wheel scrolling from accidentally changing native parameter values.
33. Allow deliberate Alt-wheel edits and finer Shift+Alt-wheel adjustments.
34. Accept kHz as well as Hz in the main filter-cutoff value field.

## LFO and gate shape editing

35. Add a shape-tools context menu to both LFO and gate graphs.
36. Copy a complete shape, including points and segment bends.
37. Paste shapes across LFOs and the native gate editor.
38. Add a bounded 32-edit local curve undo history.
39. Add curve redo, including Ctrl/Cmd+Shift+Z and Ctrl/Cmd+Y.
40. Invert a shape vertically.
41. Reverse a shape in time, including its segment curvature.
42. Halve shape depth around its centre.
43. Double shape depth around its centre with safe clipping.
44. Straighten all curved segments in one action.
45. Fit a non-flat shape to its full available depth.
46. Space all interior points evenly.
47. Create a flat shape at 0%.
48. Create a flat shape at 50%.
49. Create a flat shape at 100%.
50. Preserve the audible legacy step pattern when it is copied into a curve.
51. Clear local curve history when switching LFOs or selected presets.
52. Allow normal wheel scrolling over graphs; require Alt for bend edits.
53. Add Shift+Alt-wheel precision for segment bends.
54. Give graph tools keyboard focus and a discoverable editing tooltip.

## Envelope and filter editing

55. Copy the envelope’s five displayed AHDSR stage values.
56. Paste AHDSR between amp and filter envelopes, respecting Long x3 scaling.
57. Add a Tight pluck envelope starting point.
58. Add a Punchy lead envelope starting point.
59. Add a Smooth sustained lead envelope starting point.
60. Add a Slow pad envelope starting point.
61. Add an Organ/gate envelope starting point.
62. Reset envelope segments to straight contours from the graph menu.
63. Add Shift-drag precision to envelope nodes and bends.
64. Anchor envelope node drags to the original node so the initial click does not jump it.
65. Add a 50% guide line to envelope graphs.
66. Change filter-graph editing to relative dragging so clicking preserves the current tone.
67. Add Shift-drag precision to filter cutoff and resonance editing.
68. Add Alt-drag cutoff-only and Ctrl-drag resonance-only editing.
69. Reset cutoff and resonance to host defaults by double-clicking the filter graph.

## Preset browsing

70. Search multiple words in any order.
71. Search quoted phrases as complete phrases.
72. Exclude words or phrases using a leading minus sign.
73. Match search case-insensitively across punctuation-separated names.
74. Mark presets as favourites without rewriting their sound files.
75. Filter the bank to favourites.
76. Save favourite keys in a local browser preference file.
77. Restore the last browser category when reopening it.
78. Restore the last tag filter when reopening it.
79. Restore the last query and favourites-only state when reopening it.
80. Display an explicit no-results message with a recovery suggestion.
81. Load the highlighted search result with Enter instead of always loading row zero.
82. Add right-click favourite and Copy preset name actions.
83. Visually distinguish the currently loaded sound from a merely highlighted row.
84. Keep status and operation errors visible while the edit tools are collapsed.
85. Focus and select the search query with Ctrl/Cmd+F.
86. Open metadata editing with F2 and audition a focused list row with Space.
87. Disable unavailable bank move actions at the first and last bank positions.
88. Disable Hybridise until both parent sounds have been selected.

## Metering and musical guidance

89. Track the highest observed master peak for the current editor session.
90. Expose output peak, peak memory and headroom advice in the master readout tooltip.
91. Clear meter peak/clip memory by clicking the readout.
92. Explain resonance, filter drive and pre-filter drive in their parameter tooltips.
93. Explain analogue character, oscillator Melt and voice Life in their parameter tooltips.
94. Explain sample start, end and root-note calibration at their controls.
95. Explain loop fade, diffusion and warmth at their sample controls.
96. Explain grain mix, position, size and density at their granular controls.
97. Explain grain spray and stereo spread, including steady-choir and bass use.
98. Explain sub level/pan, noise behaviour, transition amount/time/curve and envelope Hold/Sustain at their controls.
99. Explain unison Detune, Blend, layer Gain and signed filter-envelope depth at their controls.
100. Add a common editing shortcut reminder to native parameter tooltips.

## Additional user steering during this pass

- Move Orbital Trance to the header centre, to the right of Source and before presets, with responsive spacing.
- Remove SpaceStack logos from the embedded FX rack, keeping its actual effects and controls.
- Bundle Barlow Condensed SemiBold headings, Barlow control labels and IBM Plex Mono values across native and embedded FX views.

## Verification follow-up

- Keep the compact sub controls inside their panel at 100, 136 and 180 logical pixels.
- Cache the browser preference path and detach its list model before teardown, avoiding a processor-lifetime dependency while saving UI preferences.
- Update curve editing regressions to verify ordinary scrolling leaves bends unchanged and Alt-wheel edits them.
