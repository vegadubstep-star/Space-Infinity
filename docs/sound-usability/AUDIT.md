# INFINITY 0.9.6 Sound & Play audit

All eight sound/usability workstreams are implemented. This is a development
preview based on the verified 0.9.5 release; the public release remains available.

## What changed and why

- A linear zero-drive point preserves clean source detail. Pre-filter drive
  increases continuously from zero. Reverb at zero wet retains unity dry gain.
- Filter Level Match measures the filter's input/output transfer before the FX.
  Note velocity, envelope decay and reverb tails no longer train an output-level
  follower to reduce later notes. Legacy projects retain their previous rendering.
- Saved FX mutes, wet mixes, compressor makeup and delay settings are primed at
  startup. Previous preset modulation offsets are cleared on state replacement.
- Tone, Body, Width and Space are the four primary performance controls. More
  keeps Energy and the extra assignable macro accessible. Pluck Tone opens the
  cutoff while reducing delay/reverb; bypassed full-range samples use EQ colour
  routes. Width also affects dry stereo samples without altering the centre.
- Local knob travel is more useful for frequency, resonance, drive and detune.
  Shift-drag gives ten-times finer adjustment. Host automation mapping is unchanged.
- Modulation keeps drag/drop, signed range rings, direct amount entry and polarity,
  plus route bypass/re-enable, removal and base-control reset from the context menu.
- FX open in a compact Quick view; Detail retains the complete controls and wet EQ.
  Optional Match learns a temporary comparison trim, holds it against tails and
  clears on preset change. It is not written into the saved preset.
- Ten transient-heavy presets use gentle parallel compression. One choir stab
  uses a steadier vowel window and a fuller short envelope. Embedded samples,
  stable preset keys and personal replacement priority remain intact.

## Measured bank

| Check | Result |
| --- | --- |
| Freshly installed active sounds | 300 plus Init |
| Native audio scenes | 600 |
| Active-note level, minimum / median / maximum | -20.11 / -18.00 / -17.82 dB |
| Maximum 4x true peak across normal and stress scenes | -0.60 dBTP |
| Default gain target | -18 dB K-weighted active-note level, headroom constrained |
| Default sounds constrained by transient headroom | 16 |
| Stress scenes engaging output safety | 149 / 300 |
| Similarity-screen candidates above 0.9985 | 0 |
| Installed-source or measurement errors | 0 |

The active-note metric uses 50 ms windows and is **not standard integrated LUFS**.
Conventional 400 ms gated LUFS is retained separately in the detailed report.
The meter was independently checked against FFmpeg ebur128 to within its 0.1 LU
printed precision. Normal/stress scenes, level constraints and similarity-screen
limits are explained in [METHOD.md](METHOD.md). Safety engagement in stress scenes
is reported openly; these deliberately push chords, velocity and macros together.

## Verification

- Full native suite: **30/30 passed**, including installed-bank provisioning,
  owner-edit protection, sample/oscillator layering, core audio, repeated-note
  stability, noise, modulation, hardware layout and analogue tests.
- Native VST3 and standalone builds completed.
- Unity dry/zero-drive and cold-start DSP checks at 44.1, 48 and 96 kHz passed.
- All **1,248 host parameter mappings** match the inventory from the actual public
  0.9.5 installer: IDs, order, types, defaults, ranges and choices unchanged.
- All 48 embedded sample payloads and the bank preset identities are preserved.
- Final installed-bank measurements match the bundled bytes and reviewed settings.
- Windows installer, native DPI screenshots and Windows suite: **not run for
  0.9.6 yet**. Packaging is held for the owner’s subsequent Space Stack rack request.

## Space Stack request

The owner wants both the separate Space Stack effects engine and its visual design
inside Infinity. The design brief is available; the separate source project has
not been found in the connected repositories. Its repository/project link or
source ZIP is required before native integration and final preset revalidation.

[Full bank report](BANK_REPORT.json), [parameter compatibility](PARAMETER_COMPATIBILITY.json),
[source preservation](SOURCE_PRESERVATION.json), [independent meter check](METER_VALIDATION.json).

Automated measurements cannot establish subjective perfection or cover every
possible automation path. FL Studio listening and performance evaluation remain
part of the preview test, especially at a user's chosen sample rate and buffer.
