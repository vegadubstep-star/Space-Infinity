# Preset effects rack and Space Stack displays

The preset rack now uses the time-domain presentation from the supplied Space
Stack source (particularly `SpaceStack/Focus.inc`) for delay and reverb. The
existing embedded Space Stack rack remains available under **Extra FX**.

- Delay: left/right repeat stems, feedback decay, actual synced/offset timings
  and ping-pong indication. Drag vertically to adjust feedback; Shift is fine.
- Reverb: filled decay target and a high-frequency decay overlay. Drag vertically
  for size and horizontally for damping. The displayed tail time is explicitly
  approximate: this engine exposes room size rather than a measured T60 control.
- Convolver: prepared impulse waveform, including pre-delay, envelope, reverse
  and minimum-phase processing, with its actual prepared duration.
- Chorus and flanger: clear L/R modulation guides, labelled lanes, moving markers
  and cycle time. Rate, depth, Dimension voicing and flanger stereo settings
  determine the drawing. These are parameter guides, not captured audio waves.
  Double-click switches to the optional actual stereo phase/correlation analyser.
  Its taps use a host-rate window even with the oversampled core and are inactive
  when the analyser is not displayed, hidden or scrolled out.

**Preset FX** supports adding/removing the nine existing effect types, dragging
headers to reorder, earlier/later buttons, individual folding and Fold All.
There is one instance of each preset effect type; Extra FX retains Space Stack's
separate multi-effect rack. Removing bypasses the effect while keeping settings
for re-adding it. Folding only changes the view. Reordering changes audio routing.
Order, rack membership and folded states are stored in presets and host projects.

The original order is retained for states without layout metadata:
distortion, rhythm, compressor, chorus, flanger, phaser, delay, reverb, convolution.
Invalid or duplicate saved routing entries fall back to that complete order.
Live order changes use a short fade at block boundaries. The audio callback uses
an atomic packed order; routing adds no allocation or mutex acquisition.
No host parameters have been added or renumbered.

The Space Stack EQ and its delay/reverb wet EQ retain Spectrum, Heatmap and
Heatmap + Spectrum. The separate seven-band preset EQ remains curve-only.

Verification entry point: `SpaceInfinitySmoke --preset-fx-rack-tests [capture-dir]`.
It checks deterministic audible routing changes, invalid routing, state recall,
drag/drop, add/remove, fold state, responsive repeat graphics and actual stereo
stage taps. This change does not update the previously packaged Windows installer.

Local validation: PresetFxRack, SpaceStack, SecondPass, StudioWorkflow and
StudioSmoke all passed (24.96 seconds). StudioWorkflow includes all 10,541 control
response profiles. A bare Linux Xvfb server needs standard WM atoms initialised;
use `scripts/prepare-headless-wm-atoms.py --juce <JUCE-source>` with DISPLAY set.
This is test-display setup, not a product workaround. Windows validation and
installer verification run separately for the 0.9.11 package.
