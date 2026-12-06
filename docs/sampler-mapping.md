# Mapped instruments in Infinity

Infinity can import a single WAV or a bounded SFZ instrument whose recordings are WAV files. Choose **IMPORT CLEAN** on the sampler. SF2/SoundFont files are not directly supported.

An SFZ is a text map alongside its sample folder. It tells the sampler which recording belongs to each pitch and velocity range. Recording several pitches preserves a guitar's body and attack much better than transposing one WAV over several octaves. The quality and coverage of the recordings still determine the result; mapping cannot make a single recording sound identical at every pitch.

Supported mapping:

- `<global>`, `<group>`, `<region>`, and `<control> default_path` inheritance.
- `sample`, `key`, `lokey`, `hikey`, `pitch_keycenter`, `lovel`, `hivel`.
- `tune` in cents, `transpose` in semitones, `volume` in dB, `pan` from −100 to +100.
- `offset`, inclusive `end`, `loop_start`, inclusive `loop_end` in sample frames.
- `loop_mode=no_loop`, `loop_continuous`, or `loop_sustain`. Sustain loops exit on note release. The global Loop switch can disable mapped loops; one-shot regions keep their natural attack and decay.
- A shared `ampeg_release` from 0–3 seconds, applied to the editable main amp envelope when imported.

MIDI numbers are unambiguous. Note names use C4 = MIDI 60, with sharps/flats supported. Samples must live inside the instrument folder; relative subfolders and filenames containing spaces are accepted.

```sfz
<control> default_path=samples/
<global> loop_mode=no_loop ampeg_release=0.2
<region> sample=Nylon_C3_Soft.wav lokey=48 hikey=59 pitch_keycenter=48 lovel=1 hivel=80
<region> sample=Nylon_C3_Strong.wav lokey=48 hikey=59 pitch_keycenter=48 lovel=81 hivel=127
<region> sample=Nylon_C4.wav lokey=60 hikey=72 pitch_keycenter=60
```

Maps support up to 256 regions and 128 distinct recordings, at most 16 MB per WAV and 64 MB of source WAV data per instrument. Mono/stereo WAVs may be up to 30 seconds at 8–192 kHz. Reused recordings are decoded once. Invalid maps fail before replacing the current instrument. Unsupported opcodes, overlapping layers, keyswitches, round robins, includes and scripting are rejected rather than silently producing a different patch. This is not a general-purpose SFZ player.

Each fresh note selects its matching recording; unmapped notes are silent. Octave changes select the appropriate region on subsequent notes. Continuous legato keeps the current recording while gliding, to avoid a sample switch during a held phrase. The sampler's Root value of 60 leaves mapped tuning intact; other values transpose the whole instrument. A single WAV uses its embedded MIDI root when available, otherwise 60.

Sampler trim works relative to each region's start/end. Existing crossfade, reverse, granular blend, sample gain, oscillator-B layer, filter and FX remain available. Sampler Assist does not overwrite roots or loops on mapped instruments. Presets and projects embed the map and its recordings, so they recall without the original source folder. Existing single-WAV and factory multisample states remain compatible; no host parameters were added or reordered.

For acoustic guitar, retain the recorded pick/finger transient, use one-shot playback and avoid heavy granular processing on the dry layer. Chilled trance plucks can add a quiet oscillator layer, filtered stereo delay and restrained reverb while preserving the guitar attack. Choirs and pads may benefit from a later start and a sustain loop; this should be chosen per recording.
