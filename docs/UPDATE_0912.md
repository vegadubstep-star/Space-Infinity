# SPACE INFINITY 0.9.12 — preset and performance refresh

This candidate focuses on the existing sounds and CPU use.

- Factory pads use the normal envelope range with shorter oscillator tails.
  Reverb provides the longer space instead of keeping old chord stacks alive.
- Envelope and voice timing calculations reuse identical results when their
  inputs have not changed. The 4× voice processing quality remains enabled.
- The lead category includes owner-designed interpretations, six dedicated fat
  saw/supersaw voices and a selection of contrasting recorded instruments.
- The factory choir presets use the new owner-supplied recordings. Stabs have
  clear attacks and no amplitude or pitch LFO; selected pads have quiet stable
  synth layers. Historical recordings remain available for old saved projects.
- Sample instruments use onset-reviewed recordings, keyboard zones where the
  source provides multiple notes, and crossfaded sustain loops where appropriate.
- Sustained string patches start later in the recording to avoid quiet bow
  lead-ins; short spiccato attacks receive a smaller start adjustment.
- Thirty-two of the 100 editable arp patterns use rhythmic motifs from the
  owner's MIDI examples. They transpose from the played root, retain rests and
  accents, and can still be edited. The other 68 patterns remain available.

- The main FX page is one scrolling rack. The separate standard/extra FX
  tabs have been removed, and its Multiband command opens the existing
  compressor rather than another advanced multiband. Existing effect parameters
  remain attached to their original engines so old sounds and automation remain
  editable. Existing native modules precede the additional suite modules, in
  the same order as the audio path; this does not promise cross-engine reordering.
- L/R delay repeat dots can be dragged independently. Beat sync includes
  dotted/triplet choices; Alt uses milliseconds and Shift gives finer control.
  Ping-pong sends its first right repeat at full send level rather than scaling
  it with Feedback. The displayed timing follows the actual alternating path.
- Bass Cut / High Cut shortcuts expose steep, flat cuts: up to 48 dB/oct in
  the original seven-band EQ and 96 dB/oct in the rack's parametric EQ.
- Popup editors have opaque, bounded surfaces and a Close control. Popup layers
  stay above the main-page refresh; source and modulation panels are scrollable.
- Cutoff modulation amounts have about nine times finer cutoff ring travel, with an extra
  tenfold fine mode. Route/inspector/amount controls use consistent precision
  and show signed amounts with two decimal places; saved amount ranges are unchanged.
- The LFO shape editor has visible +/- and Fit controls, up to 64x horizontal
  zoom, pointer-centred Ctrl-wheel zoom and Shift-wheel panning. Its time ruler
  follows the visible region; zoom does not edit the audio shape or cycle length.
- Main saturation compares stereo-linked input/output power and compensates
  excess level without boosting silence. Zero retains its direct bypass.
  This intentionally changes levels for nonzero saturation; factory levels
  have been recalibrated and re-rendered with the compensation included.
- Unwarped unison taps share bandwidth calculations and avoid redundant phase
  wrapping. Moving spread and FM/PWM retain their full calculation paths;
  processing remains 4x. Performance and numerical parity must be measured
  before quoting a speed improvement.
- Individual arp notes can be shortened or lengthened by dragging the right
  edge; selected-note Length supports exact entry. Independent note-offs allow
  overlaps without cutting another pitch. Older custom patterns retain their
  released gate factors, and edited lengths are stored with the preset/project.
- Help hints use readable light text and a visible, remembered Help switch.
  Mouse editing avoids taking typing-keyboard focus from the host; exact text
  entry still receives focus. Host MIDI/on-screen note continuity has native
  checks, but an actual FL Studio session still needs owner testing.

The factory bank remains 400 sounds with the same category counts and stable
IDs. Released factory fingerprints are retained so personalised replacements
are not silently overwritten by the factory updater.

Serum interpretations are native Infinity patches, not exact-format imports.
Embedded wave data is retained when available, with independent oscillator
positions in the shared table. Different filter, warp and effects models,
unavailable external tables and unsupported source modulation mean some sounds
are interpretations. The separate owner mapping records these limitations.

All 400 exact final preset payloads passed 848 measured performances, including
full-velocity repeated/sustained notes, full-macro chords/basses and 12 OPEN
macro endpoint/sweep checks. The maximum reconstructed peak was below 0 dBTP,
and the measured signal before the safety limiter also remained below clipping.
Loudness calibration retains headroom for the different crest factors.

The installer is distributed only after native Windows and installer
install/upgrade/uninstall checks pass. Owner testing in FL Studio remains a
separate listening and host check.

## Performance and articulation

- Energy, Width and Space have role-specific assignments on every factory
  sound. Sampled and mono sounds get an audible stereo path; simple subs
  retain a centred fundamental as Width introduces a quiet upper layer.
- LFO Advanced starts with Pluck Attack, Pluck Decay and Amount. Noise Pluck
  and Sub Pluck make per-note level assignments. TIMING reveals the remaining
  phase, delay, rise and smoothing controls. Custom graph editing remains.
- Classic Trance Gate adds two short openings followed by one long opening
  across a bar. It is placed first in the pattern menu.
- Delay REPEAT LENGTH optionally gates, fades or swells the echoes. Left and
  right lengths can be linked or separate, in milliseconds or musical note
  values. Softness rounds the ends. This acts on the wet return; Off preserves
  the original delay behaviour, and loading an older preset resets it Off.
- Compressor Threshold displays dB and Ratio displays :1, with exact ratio
  entry and direction explanations. Their original host ranges are preserved.
- Seven delay-articulation parameters are appended after the existing 10,541
  parameters; existing parameter IDs and indices remain intact.
