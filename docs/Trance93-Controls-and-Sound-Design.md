# SPACE INFINITY — original trance factory bank / control scaling update

## Practical sound design direction

The 26 previously reworked warm-core pads remain unchanged, including their state checksums.
The other 93 presets retain their stable IDs, names and migration history, but have been re-authored
as original Orbital Trance instruments: 32 leads, 19 plucks, 13 basses, 15 acid sounds, 9 stabs
and 5 arpeggiator/sequence sounds.

The classic uplifting direction uses alternating saw, rounded-saw, triangle and pulse layers,
rather than a single metallic signature on every sound. Individual patches use different unison
counts, tuning, width, oscillator balance, filter type, envelope contour and effects. Existing ZDF
filters, A/B Melt, direct Gin unison, and Infinity's own character controls remain available.
No protected tracks, melodies, commercial preset files, samples or MIDI were copied from references.

- **OPEN**: where a patch is designed to morph, start with 0 and turn toward 100% for a bright,
  sustained lead. It adjusts cutoff, envelope depth/sustain/decay/release and layer balance with
  output compensation. Other leads have a smaller opening range.
- **Bass**: use separate clean offbeat fundamental/sub and rolling mid-bass parts to fit kick and arrangement.
  The low-end patches use deterministic phase, mostly mono, and little or no wet low end.
- **Hard trance**: sharp response and contrasting octave/phase/PWM layers; avoid saturating every sound.
- **SPACE**: high-pass delay/reverb returns and complementary amounts, not master loudness.
- **EDGE / LAYER**: vary drive and secondary layer, not excessive blanket HF excitation.

## Research basis (public pages, not purchased courses or sound files)

- Allan Morrow, [Trance Leads – Going From Pluck To A Lead](https://allanmorrowstudios.com/trance-leads-going-from-pluck-to-a-lead-trance-breakdown-tip/): coordinated envelope and filter control.
- Luke Bond, [Uplifting Trance Masterclass](https://lukebond.store/pages/uplifting-trance-masterclass): emotional progression and musical arrangement; use separated kick/sub/mid-bass roles in a mix. Public course information only.
- Esential Music Productions (assumed meaning of EMP), [Trance Serum Bank](https://esentialmusicproductions.com/producto/trance-serum-presets/): commercial genre coverage and layered sound-design roles; no bank content copied.
- FigBug, [Wavetable PluginProcessor.cpp](https://github.com/FigBug/Wavetable/blob/master/plugin/Source/PluginProcessor.cpp): strongly curved AHDSR parameter travel makes small time values useful. Infinity follows the UI principle without changing released host normalization or physical stored values.

## Control scaling

The corrected editor retains the original host automation and state parameter values.
Attack/hold and glide retain fine time curves; decay and release have separately tuned curves.
Detune and unison ranges use a 2.2-power UI response instead of 1.5, with slower drag travel.
Main/secondary cutoff controls use logarithmic frequency travel. Pan, sustain and discrete steps
remain appropriately linear or stepped. Shift-drag is ten times finer; double-click resets;
type a time in ms or seconds for exact entry. LONG x3 and PAD x12 now allow full physical attack
and release ranges instead of clamping mouse and keyboard travel at one displayed second.

All effects, presets, automation and project-state parameters are still physical values; the
taper affects mouse/keyboard/wheel interaction and visual indication, not the sound engine.

## Testing scope

The accompanying reports are from the actual native Windows test executables. The representative
auditions are original note patterns, 48 kHz 24-bit stereo, at genre-appropriate tempos. Native
audit results are objective signal checks, not promises of artistic quality or real FL Studio
performance on a particular computer. This is a private Windows test build, not a macOS release.
