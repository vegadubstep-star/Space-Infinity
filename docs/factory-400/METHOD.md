# Factory 400 validation for 0.9.12

The core library installs 400 sounds plus Init, grouped as Bass, Leads,
Plucks, Pads, Stabs, Instruments and Arps. Stable IDs survive category ordering
and sound revisions. The bank and mapped recordings are embedded; no manual
bank import or external sample folder is required. The owner's recording
reference guide remains separate from the public source.

`NATIVE_RENDER_AUDIT.json.gz` contains the latest evidence for each exact
preset payload; the finalisation script verifies the complete measured bank. All 400
current names were directly rendered. The earlier `PAD_RENAMES.json` and
`WINDOWS_099_*` files are historical 0.9.9 evidence, not a new installer check.

At 48 kHz, the auditor uses 256/257-sample blocks, repeated notes and held
notes. Pads receive longer holds. Raw calibration performances use velocity
110; final repeated/sustained and stress performances use velocity 127.
Twelve representative basses, leads, plucks and pads also receive OPEN macro
endpoints and continuous sweeps at velocity 110. Stress performances set all assignable and
performance macros to maximum, using chords or an octave-lower bass note.
Measurements include LUFS, sample/reconstructed 4× true peaks, pre-safety
peak, spectral balance and RMS envelopes. The earlier 45.5-second stability
report is historical evidence and is not relabelled as this new bank.

The refresh replaces repeated colours with interpreted owner designs,
contrasting recorded leads, straight choir stabs and separate saw/supersaw
architectures. Flagged pad and keys pairs were rebuilt and re-rendered.
All 400 final payloads have new audio evidence; the final pass contains 848
performances. The number of earlier development renders is not added to the
shipping coverage count.

Native checks verify numerical parity for the new unison bandwidth cache at
1/4/8/16 voices and exact envelope/timing/coefficient reuse. The audio engine
retains 4x voice processing. Main saturation deliberately changes levels for
nonzero drive; calibration and final renders include its stereo-linked power
compensation rather than reusing the older saturation measurements.

Gains balance perceived level with measured peak headroom. They do not force
identical peaks, and these reference performances cannot guarantee equal
loudness for every MIDI part, automation move or added effect. The measured
final peaks remain below 0 dBTP without relying on the output safety limiter.

Similarity review flags within-category pairs above both 0.995 spectral and
0.995 envelope cosine similarity. No final pair reaches both thresholds;
this does not prove listeners will perceive every pair as different. Several
sounds intentionally share a classic synthesis family. Owner listening and
independent real-DAW tests remain necessary.

Native regressions check fresh/repeated installation, the released 0.9.9
fingerprint upgrade, owner edit/rename preservation, portable guitar exports,
mapped roots/velocity/loops, stereo bass fidelity, hybrid oscillators, glide
and editable arps. All 10,541 existing host parameter IDs, indices, ranges and defaults are preserved; seven new delay-articulation parameters are appended.
See the delivered `WINDOWS_NATIVE_TESTS.txt` and the Windows validation section
of `VALIDATION.json` for this build's platform status. The earlier
`flagship-sound` audit retains its original 0.9.10 provenance.

```
SpaceInfinitySoundAudit OUTPUT collection-max 1 401 native-vst3/Presets/Factory400/Infinity_Factory_400.zip
python scripts/anthem-bank/validate.py
```

Inspired patches are original interpretations; audio-identical recreations
and independent hardware comparisons have not been established.
