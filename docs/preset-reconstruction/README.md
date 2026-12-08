# Preset reconstruction workflow

The 0.9.13 reconstruction work is a candidate-authoring pipeline. It does not
replace the released factory bank until selection and release checks finish.

For each accessible source, the private ledger records the original file hash,
saved controllers, oscillator tuning, wave resources, envelopes, filter model,
every active modulation assignment, effects, adaptations and native payload hash.
Unsupported formats and missing resources are recorded rather than guessed from
preset names. Native algorithms are interpretations, not the source engines.

`reconstruct_uploads.py` reads separately decoded Serum data. The offline format
reference tools remain outside the plugin source; no third-party decoder runs
inside the instrument. `serum2_intermediate.py` retains the wider architecture's
limitations. `reconstruct_ms20.py` reads checked MS-20 program blocks; it does not
invent mappings for the other Korg formats or unknown LegacyCell revisions.

The source controller positions are resolved before physical-unit conversion.
The FXP unison menu starts at one voice. Envelope time knobs use the source time
law. Independent tables retain their own scan halves, with disclosed limits;
extra envelope destinations can use editable one-shot LFOs. Per-preset stack
budgets and shorter pad note tails limit unnecessary polyphonic workload.

Each candidate must pass these separate stages:

1. Source and native payload validation, including resource hashes and ranges.
2. Native dry/body/open core renders for silence, finite output and timbre review.
3. Cross-bank similarity review against the existing 400 and other candidates.
4. Six independent performance-control checks at maximum MIDI velocity.
5. Full-FX notes, chords, tails and macro extremes, then clean-level calibration.
6. Re-render the exact calibrated payloads and check pad CPU with overlapping chords.
7. Choose a balanced 400, preserve previous factory fingerprints and owner edits,
   then run the installer, upgrade, host and asset checks for the branded build.

`validate_reconstruction.py` only attaches native evidence when its input-bank
hash matches. Superseded surveys remain distinguishable from current evidence.
A core-tone pass does not mark a preset as finished or establish source-audio
identity. Missing factory wavetable references and source-only sample payloads
remain review blockers for faithful reconstruction.
