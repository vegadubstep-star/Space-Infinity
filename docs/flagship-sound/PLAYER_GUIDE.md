# Getting the best sound from Infinity

## Start with the source

Choose Bass, Leads, Plucks, Pads, Stabs, Instruments or Arps in BANK. The
factory sounds install with the instrument. Play in the intended register:
a bass patch tested around E2 will behave differently four octaves higher.
Use COMPARE to return to the loaded sound before deciding whether an edit helps.

Each oscillator has its own source selector. A sample can play with the
second oscillator; enable the second oscillator and balance their gains.
Set a recording's Root to its original MIDI note before changing Octave.
Sample Start changes the attack; move it gradually while repeating short notes.
Loop Fade smooths a sustain join. Granular Mix at zero leaves normal playback;
raise it gently when you want texture rather than a clear transient.

For a clean sample comparison, use the sample's ORIGINAL comparison control.
Match playback pitch and output level to the source. Stereo Width changes the
side signal; centre/polarity differences in the original recording can also
change the apparent weight when summed to mono.

## Bass weight and filter character

Keep SUB centred. Leave its filter-routing button off for an unfiltered bass
foundation, or switch it on if you want the filter envelope to shape it.
More unison is not always heavier: centred one-voice or three-voice bass often
has a more stable fundamental. Use width mainly on the upper layer.

INPUT DRIVE is before the filter. SATURATION follows the filtered voices.
They have different jobs: input drive changes the response of resonance;
output saturation adds harmonics to the finished tone. Begin with small
amounts and compare at equal master level. A louder result can conceal a
loss of transient detail.

For acid, select Acid Resonant, use a short FILTER ENV decay with little
sustain, raise resonance, then automate Cutoff. Input Drive acts inside the
acid circuit. For a rounder sound use Analogue ZDF, add a little Character,
and retain some centred sub. The response graph describes the small-signal
filter shape; nonlinear drive also depends on the level going into it.

LEVEL MATCH compensates filter-related loudness changes. It is useful while
opening a pluck into a lead. It is not a mastering loudness target. OPEN/TONE
assignments vary by preset: inspect their routes before changing them.

## Precise controls and modulation

Shift-drag gives finer movement. Enter an exact value in the value field;
times accept units such as `5 ms` or `0.25 s`. Double-click a knob to reset it.
Envelope Attack, Hold, Decay, Sustain and Release alter the visible shape.
Short attack and release still use the existing de-click protection when enabled.

Drag an LFO, envelope or macro source onto a supported knob. Edit its signed
amount in the destination's modulation controls or ROUTES. A negative amount
moves the parameter in the opposite direction. The knob's base value remains
the resting setting. Turn the LFO off when checking the unmodulated tone.

VOICE LIFE opens independent pitch and filter movement. It does not fade
amplitude. NOTE MORPH opens the transition from one oscillator to the other;
set the duration and direction there. Glide is pitch movement between played
notes in Mono/Legato, including samples. It is separate from Note Morph.

## Level, saving and CPU

Use the master L/R meters and output level together. The loudest safe setting
depends on note count, velocity, macros and effects; a single note's peak does
not guarantee headroom for chords. Output Safety remains a final safeguard.
If the sound feels flattened, lower the source/effect gains before raising
the master. Compare sounds at matched perceived loudness.

Save a new sound with EDIT / SAVE. Replace stores your version of a factory
sound; it is kept during bank updates. Add your creator name and tags so it is
easy to find. Export factory edits to share the polished versions back with the
developer. Keep a separate copy of the export.

For CPU pressure, first close unused extra instances and raise the DAW buffer
while composing. Inspect long releases, voice count, unison and enabled effects.
Reduce only what the arrangement does not need, or render/freeze the finished
part. Infinity retains its 4× core processing; these refinements do not trade
oversampling or active voices for a hidden quality reduction.

Older saved projects and personal presets retain their original sound path.
New Init sounds and the updated factory bank use the refined path. Loading an
old project is therefore intentionally not an automatic timbre change.
