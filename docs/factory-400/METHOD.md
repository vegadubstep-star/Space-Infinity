# Factory 400 validation

The initial library contains 400 presets plus Init. Each sound has a stable
ID; category grouping never changes that ID. The bank and mapped guitar
recordings are embedded in the instrument. No external sample folder or bank
import is required. The owner's recording-reference guide is kept separately.

`NATIVE_RENDER_AUDIT.json.gz` records the final 400 native states. Each entry
includes the SHA-256 of the exact tested preset payload. `VALIDATION.json`
records the final bank hash, scenario counts and measured bounds. The merge
script rejects any shipping state changed after its native render.

The owner subsequently requested removal of “Veil” from 55 pad names.
`PAD_RENAMES.json` records these cosmetic edits. The merge script compares
both complete XML states and permits only `presetDisplayName` to differ.
For these rows, `native_input_sha256` remains the actual rendered state hash;
`shipping_payload_sha256` identifies the renamed state. Every sound setting,
sample reference and modulation route remains identical. Windows bank recall
tests also load all 400 final names.

The auditor renders at 48 kHz with 256/257-sample blocks. Normal performances
include repeated notes and a longer hold; pads get a longer held note. Bass
and OPEN patches also receive fixed macro endpoints and a continuous OPEN
sweep. Stress performances set all three assignable and performance macros
to maximum, using a chord or an octave-lower bass note. Measurements include
LUFS, output/sample and reconstructed 4× true peaks, the peak before output
safety, spectral balance and an RMS envelope. Eight representative sounds
also receive 45.5-second repeated-note stability tests.

Reference gains balance perceived level against the highest tested peak.
High-crest transients retain headroom; levels are not forced to identical
peaks. This is a reference-performance calibration, not a guarantee of equal
loudness or clipping-free output for every possible MIDI chord, automation
lane or added effect. The measured maximum remains below 0 dBTP without
depending on hard clipping. OPEN compensation changes existing post-FX trim
routes and leaves the default macro-zero tone unchanged.

The similarity scan compares sounds within their category. It flags pairs
whose normalised spectral and envelope cosine similarities both exceed
0.995; matching left/right audio hashes are checked separately. The final
bank has no pairs at that threshold. This does not prove that listeners will
perceive every pair as different. Several sounds intentionally share a
classic synthesis family. Producer listening in a DAW remains necessary.

Native regression checks cover automatic installation, category order,
replacement preservation, old-bank retirement, portable guitar exports,
mapped sample roots/velocity/loops, stereo bass fidelity, independent hybrid
oscillators, glide and editable arps. The parameter inventory is compared
field-for-field with the preceding release. These checks do not constitute
a new Windows installer or owner DAW listening approval.

To reproduce a full bank audit with the built native target:

```
SpaceInfinitySoundAudit OUTPUT collection 1 401 native-vst3/Presets/Factory400/Infinity_Factory_400.zip
python scripts/anthem-bank/validate.py
```

Inspired patches are original interpretations. They are not endorsed by the
referenced artists and have not been verified as audio-identical recreations.
