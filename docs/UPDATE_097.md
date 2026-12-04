# SPACE INFINITY 0.9.7 — embedded SpaceStack

Infinity's FX page now contains the actual native SpaceStack 0.6.0 suite supplied
by the owner. The original effect algorithms and parameter ranges are reused;
the embedded editor retains the standalone controls and graph interactions,
with its original cyan and multicolour palette, selected by the owner.
Infinity's main controls reuse the actual SpaceStack hardware renderers too.

The rack supports 16 ordered slots, duplicate modules, module bypass, output
controls, gain matching, chain and module presets, A/B, undo/redo, quality modes,
external sidechain and MIDI. Available modules are Filter, Chorus, Convolve,
Distortion, Flux/Space, Utility, Parametric EQ, Multiband Advanced, Multiband,
Delay, Reverb, Phaser, Flanger, Enhancer and Trance Gate. The 18 original impulse
responses and the standalone factory chains are included.

The source suite's DSP runs after the existing preset effects and before
Infinity's master gain and final output protection. **PRESET FX** opens the
original effects used by the existing sounds; **SPACE STACK** opens the new rack.
An untouched empty rack leaves the previous audio path unchanged. Existing 300
factory sounds retain their settings and install automatically.

All existing host parameter IDs and indices remain at the beginning of the
automation list. Original SpaceStack parameters are appended with `SS_` IDs and
mirrored in both directions, so edits inside the suite and host automation use
the same values. Rack order, custom impulses, A/B and editor settings are stored
with the Infinity preset/project.

The source archive and unchanged DSP hashes are recorded in
[SPACESTACK_SOURCE.json](appearance/SPACESTACK_SOURCE.json). Native comparison,
state, automation, routing, latency and UI checks are recorded with the source
audit. All 60 module captures at four scales are pixel-identical to an independent
render of the uploaded source; complete rack frames differ only at the embedded
resize handle. See [visual reconstruction](appearance/SPACESTACK_GUI_RECONSTRUCTION.md).
This preview does not replace the public 0.9.5 release.
