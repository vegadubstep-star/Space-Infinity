# Sound & Play measurement method

The native engine renders the sounds. This is not a comparison of preset names
or parameter lists, and it does not substitute a different software synth.

## Core signal and recall

Zero-drive continuity and zero-wet reverb are checked at 44.1, 48 and 96 kHz.
The revised path has a linear zero-drive point and unity dry reverb. A saved
state without `signalFlowRevision` retains the previous rendering. Host parameter
IDs, ordering, defaults, choices and limits are compared against the inventory
inside the published 0.9.5 installer, rather than an assumed source baseline.

Stage output mutes must work from the first sample. Internal compressor makeup
and delay time/output are also checked from a cold start. State recall must
clear the previous sound's cached modulation offsets. MIDI readout must preserve
all original host events and their host-rate timestamps across modulation chunks.

## Preset level and headroom

All 300 active factory presets are loaded from a fresh runtime library. Each
has a 6.4-second repeated/held-note scene, plus a four-second stress scene with
maximum velocity, three registers, chords for non-bass sounds, and maximum
performance controls. The complete parameter snapshot and installed file hash
are recorded. Sample data remain embedded; no external sample folder is needed.

Version 0.9.8 also renders the same repeated/held-note phrase with the Open
macro at 50% and 100%: four scenes per preset, 1,200 final scenes in total.
Matched-note preliminary renders guide bounded Open compensation and static
reference gain, then an independent fresh install is rendered after baking.
Each final state hash, native host parameter count and performance route is
recorded and checked against the shipped recipes and bank files. Source PCM,
wavetable and impulse data are compared byte-for-byte with the prior bank.
Five high-pass/band-pass Open mappings receive a focused second calibration and
20 supplemental scenes. Their rechecked rows replace the initial rows in the
final 1,200-scene dataset; the other 295 preset payload hashes remain unchanged.

Standard gated BS.1770 K-weighted loudness uses 400 ms windows with 75% overlap,
absolute -70 LUFS gating and relative -10 LU gating. The fixed 48 kHz meter is
independently checked against FFmpeg's `ebur128` implementation using continuous
and interrupted stereo test signals. The comparison is in METER_VALIDATION.json.

A separate, explicitly named **active-note level** uses the same K weighting and
gating with 50 ms windows. It is not reported as standard integrated LUFS. This
shorter analysis helps compare short stabs with held sounds without penalising
all their silent gaps. Static preset gain targets -18 dB on that metric, subject
to a 0.90 linear default peak ceiling (approximately -0.92 dBFS). Neither metric
is a guarantee that every articulation will sound equally loud to every listener.

Four-times oversampled peaks, raw pre-safety peaks, RMS, bass/mid energy and tails
are recorded. Stress scenes verify finite audio and peak headroom; they also
report where the existing output safety engages. Output safety is a last guard,
not the source of the default level target. Natural attacks are retained when
matching would require flattening the sound.

## Similarity screen

A combined feature vector compares 64 spectral bands, 64 transient bands and
48 envelope segments, weighted 50/20/30. Correlation above 0.9985 flags a pair
for investigation. This screens obvious overlap but cannot establish subjective
uniqueness. It is not sufficient grounds to delete a useful preset automatically.

## Reproduction

`SpaceInfinityReview` is a native authoring target in CMake. Its output includes
all requested scenes, parameters and source hashes. `scripts/studio-workflow/calibrate.py`
derives reference trim and Open compensation from matched-note renders;
`scripts/sound-usability/bake.py` writes the reviewed
recipes to bundled resources while retaining factory update hashes. `report.py`
checks a second fresh installed-bank render against those exact bundled bytes.
No authoring script writes to a customer's library.

The final BANK_REPORT.json gives the actual outcomes, not just the intended
thresholds. NATIVE_MEASUREMENTS.json.gz retains the detailed engine measurements.
