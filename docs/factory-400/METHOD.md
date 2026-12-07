# Factory 400 validation for 0.9.10

The core library installs 400 sounds plus Init, grouped as Bass, Leads,
Plucks, Pads, Stabs, Instruments and Arps. Stable IDs survive category ordering
and sound revisions. The bank and guitar recordings are embedded; no manual
bank import or external sample folder is required. The owner's recording
reference guide remains separate from the public source.

`NATIVE_RENDER_AUDIT.json.gz` contains the latest evidence for each exact
preset payload; the merge script rejects an untested payload hash. All 400
current names were directly rendered. The earlier `PAD_RENAMES.json` and
`WINDOWS_099_*` files are historical 0.9.9 evidence, not a new installer check.

At 48 kHz, the auditor uses 256/257-sample blocks, repeated notes and held
notes. Pads receive longer holds. Bass and OPEN patches receive macro
endpoints and continuous sweeps. Stress performances set all assignable and
performance macros to maximum, using chords or an octave-lower bass note.
Measurements include LUFS, sample/reconstructed 4× true peaks, pre-safety
peak, spectral balance and RMS envelopes. Nine representative presets also
receive 45.5-second repeated-note checks.

The 0.9.10 pass retains the bank's reference-performance loudness balance,
correcting four measured outliers. One pad was redesigned to separate it
from a similar glass-choir pad, then levelled and re-rendered. The final bank
has 1,824 tested performances. The final five changed presets have fresh
native measurements; unmodified payloads retain their full-bank measurements.

Full-bank tone renders preceded final exact acid-coefficient memoisation.
Forced-recalculation tests verify bit-identical circuit samples, and 18 native
benchmark scene hashes verify identical integrated audio after caching. This
optimisation does not alter the tone algorithms used for the bank renders.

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
and editable arps. All 10,541 host parameter definitions/order are preserved.
See `../flagship-sound/VALIDATION.json` for the current platform status.

```
SpaceInfinitySoundAudit OUTPUT collection 1 401 native-vst3/Presets/Factory400/Infinity_Factory_400.zip
python scripts/anthem-bank/validate.py
```

Inspired patches are original interpretations; audio-identical recreations
and independent hardware comparisons have not been established.
