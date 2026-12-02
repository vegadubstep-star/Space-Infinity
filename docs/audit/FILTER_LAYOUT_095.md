# Final filter layout for 0.9.5

Noise and sub occupy the bottom of the upper filter section. On the default
wide layout their controls are inline; compact windows use NOISE and SUB
buttons in the same section to open complete controls without crowding.

The filter envelope below retains the LFO panel height and the full filter
column width for its six knobs. Its visualiser alone matches the amp visualiser
width and height. The Amount control therefore keeps a full-width control row.
No sound parameters or factory preset settings change with this layout update.

HardwareUI checks all five window sizes, matching visualiser dimensions and
an Amount control width of at least 48 pixels. NoiseModes tests the compact
popup and actual playback-mode parameter change. PitchTravel checks the inline
sub panel or its compact button, plus the existing keyboard and pitch controls.
