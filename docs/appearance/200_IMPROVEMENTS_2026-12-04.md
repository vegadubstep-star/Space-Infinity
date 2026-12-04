# Infinity — second 100-improvement pass, 4 December 2026

Implementation checklist; validation is recorded separately. New tools use graph context menus and the browser’s VIEW menu to keep the main page clear. Existing host parameter identities and factory preset sound files are preserved.

## Sample editing (30)

1. Use the same plot bounds for drawing and editing trim markers.
2. Label trim handles IN and OUT.
3. Draw clear triangular trim handles.
4. Preserve trim values on mouse-down instead of jumping to the click.
5. Offer Shift-drag precision for trim handles.
6. Cancel a trim drag with Escape.
7. Report cursor, IN and OUT times in the waveform tooltip.
8. Show the selected trim duration beneath the waveform.
9. Report the full sample duration in the tooltip.
10. Show source sample rate and channel count.
11. Label the visible time range when viewing a zoomed sample.
12. Show the detected onset with a distinct guide.
13. Move IN directly to the detected onset.
14. Snap IN to a nearby real zero crossing.
15. Snap OUT to a nearby real zero crossing.
16. Reset IN/OUT to the complete sample.
17. Zoom around the pointer with Alt-wheel.
18. Restore the full waveform view in one command.
19. Fit the view to the selected trim.
20. Zoom with the + and - keys.
21. Pan a zoomed view with middle-drag or Shift-wheel.
22. Select IN or OUT with S/E.
23. Nudge a trim handle by individual sample frames with the arrow keys.
24. Nudge by ten sample frames with Shift-arrows.
25. Move the selected handle to its legal endpoints with Home/End.
26. Copy normalized trim boundaries.
27. Paste trim boundaries into another sample.
28. Undo sample edits with a bounded 32-step history.
29. Redo sample edits.
30. Highlight the sample display during a valid WAV drop.

## Live output inspection (12)

31. Freeze the display while audio continues playing.
32. Keep all channel views available within the same frozen display snapshot.
33. Inspect the mono sum explicitly.
34. Inspect the left output channel.
35. Inspect the right output channel.
36. Choose display-only gain of 1x, 2x or 4x.
37. Read stereo output peak in dBFS.
38. Read stereo output RMS in dBFS.
39. Highlight clipped waveform samples separately from visual magnification.
40. Add symmetric amplitude guides to the scope.
41. Select 10, 30 or 100 ms time windows from the scope menu.
42. Use deliberate Alt-wheel time adjustment while ordinary wheel events scroll.

## MIDI performance (12)

43. Track damper pedals independently across all 16 MIDI channels.
44. Hold polyphonic oscillator notes under CC64.
45. Hold mono notes under CC64.
46. Hold legato notes under CC64.
47. Hold sample voices under CC64.
48. Release deferred note-offs when the pedal rises.
49. Retain physically held fallback keys in mono and legato modes.
50. Preserve a newly pressed copy of the same pitch when the pedal rises.
51. Clear pedal state on All Notes Off.
52. Clear pedal state on All Sound Off.
53. Release deferred notes on Reset All Controllers (CC121).
54. Clear pedal state on playback preparation and preset/state reset.

## Envelope shaping (14)

55. Undo local envelope edits.
56. Redo local envelope edits.
57. Copy/paste stages and their contour settings together.
58. Reset Attack independently to its host default.
59. Reset Hold independently to its host default.
60. Reset Decay independently to its host default.
61. Reset Sustain independently to its host default.
62. Reset Release independently to its host default.
63. Reset all stages and contours together.
64. Set Decay to an eighth note at the current tempo.
65. Set Release to an eighth note at the current tempo.
66. Halve all timed stages while preserving Sustain level.
67. Double all timed stages while preserving Sustain level.
68. Copy an envelope time/level readout to the clipboard.

## Filter control (12)

69. Report the current filter mode, base cutoff/resonance and sounding cutoff on hover.
70. Tune cutoff in semitone steps with left/right arrows.
71. Use Shift-left/right for finer cutoff tuning.
72. Adjust resonance by one percentage point with up/down arrows.
73. Use Shift-up/down for one-tenth-percentage-point resonance steps.
74. Reset cutoff independently from the filter graph menu.
75. Reset resonance independently from the filter graph menu.
76. Copy filter tone including mode and shape parameters.
77. Paste a complete copied filter tone.
78. Cancel a filter graph drag with Escape.
79. Add a labelled dB axis to the expanded filter response.
80. Distinguish the zero-dB response reference line.

## Preset workflow (20)

81. Remember the 20 most recently auditioned bank sounds.
82. Browse only recent sounds with a stable navigation order.
83. Filter to factory sounds.
84. Filter to user sounds.
85. Filter to edited sounds, including metadata edits.
86. Sort the visible result list A-Z without rewriting bank order.
87. Sort the visible result list Z-A without rewriting bank order.
88. Group the visible result list by sound type without rewriting bank order.
89. Search specifically within preset names with name:.
90. Search specifically within tags with tag:.
91. Search specifically within sound types with type:.
92. Search specifically within creator names with creator:.
93. Combine search alternatives with |.
94. Hide internal revision tags from row summaries while retaining the metadata.
95. Omit empty creator/tag separators.
96. Preserve the highlighted row when toggling a favourite.
97. Audition the previous sound within the current filtered view.
98. Audition the next sound within the current filtered view.
99. Normalize user tags by trimming and removing case-insensitive duplicates.
100. Show the loaded sound’s position within the current results.

## Additional defects found during this pass

- Use cached stereo waveform overviews for zoom, outside the audio-data lock.
- Include right-only sample energy in waveform and onset analysis.
- Avoid integer overflow when building waveforms for long high-rate samples.
- Reject non-finite WAV data before replacing the current sample.
- Offer 5/10/25 ms loop crossfade starts that enable looping.
- Distinguish stereo cancellation from silence in the mono scope view.
- Validate bundled font identity without platform-specific family-name assumptions.

## Finding the new tools

- **Sample waveform:** right-click for onset/zero-crossing trim, loop fades and history. Alt-wheel zooms; middle-drag pans. S/E chooses IN/OUT, then arrows move the handle one sample frame (Shift: ten). Ctrl/Cmd-Z undoes a sample edit.
- **Live output:** right-click for channel views, display magnification, freeze and time windows. Space freezes only the picture; sound keeps playing. Magnification does not raise output gain.
- **Amp/filter envelope graph:** right-click for copy/paste with contours, undo/redo, stage resets, half/double time and tempo-based decay/release.
- **Filter response:** left/right arrows change cutoff by semitones; up/down changes resonance. Hold Shift for finer steps. Right-click to copy/paste a tone or reset cutoff/resonance.
- **Preset browser:** VIEW selects origin/recent filters and display sorting. The bottom arrows and Alt-left/right navigate only the current results. Search examples: `type:bass -tag:acid`, `creator:Orbital`, `name:"choir stab" | tag:choir`. Sorting the view does not rearrange the saved bank.
- **Sustain:** CC64 now holds oscillator and sample voices, including mono/legato. Pedal-up releases notes no longer held on the keyboard.

## Follow-up logo adjustment

At the owner's request, replace crimson logo inlays with cool cyan-blue metal and remove the rectangular recessed logo plate. The silver logo sits directly on the header; output-reactive illumination remains available.
