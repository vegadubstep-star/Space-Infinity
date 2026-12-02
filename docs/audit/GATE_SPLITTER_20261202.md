# Gate and sidechain revision — 2 December 2026

The frequency splitter is shared by the FX rack and the dedicated Gate page.
Choose Full, Bass, Mid or High, then drag the crossover handles or type Hz/kHz.
The highlighted range is processed; the other bands pass through the existing
phase-aligned Linkwitz–Riley crossover. The same selection applies to a drawn
rhythmic curve and to host audio sidechain ducking. It is a band selector, not a
three-band tone equalizer. There is no additional hidden EQ gain.

The gate now opens directly onto a wide editable curve. Twelve numbered shape
slots can feed cutoff, resonance, volume and pan independently. The current slot
and other stored shapes are included in project/preset state. Existing step
patterns remain compatible and become editable curves on first edit.
Timing controls use Rate, Swing, Phase, PWM, Smooth and Snap. MIDI note retrigger,
note gate, velocity-to-PWM and pitch-to-rate are separate options. Audio detector
controls are tucked behind AUDIO SIDECHAIN; the splitter stays visible there.
The menu separates 20 trance-gate patterns from 8 sidechain curves. The patterns
were programmed for Infinity, with different pulse counts, syncopations and
recovery times; they are not extracted Xfer presets.

Workflow research:

- https://xferrecords.com/products/lfo-tool/
- https://blog.faderpro.com/plugins/how-to-use-xfer-records-lfo-tool/
- https://www.musicradar.com/reviews/tech/xfer-lfotool-444811
- https://www.loopmasters.com/articles/3141-LFOTool-custom-LFO-shaper-plugin-from-Xfer-Records-Rob-Jones-user-guide

These inform the familiar editor layout, 12 slots, timing and routing concepts.
This is an Infinity implementation, not a claim of identical proprietary DSP,
MIDI CC output or complete LFOTool feature parity.

Native validation is tracked in RhythmWorkflow and StudioSmoke: independent
slot routing, slot recall, Hz timing independent of tempo, SVF response,
external bass-only ducking with high-band preservation, crossover editing,
classic musical gate pulse counts, and editor captures at five sizes.
Windows packaging and release remain on hold. The wider 300-preset review still
needs the final freshly installed-bank audio pass before it is called complete.
