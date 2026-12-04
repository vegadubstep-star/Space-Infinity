# SPACE INFINITY 0.9.6 — Sound & Play development preview

Unreleased refinement branch, based on 0.9.5. The published v0.9.5 installer has
not been replaced. This preview includes the industrial Orbital Trance finish.

New sounds use a linear zero-drive path and a unity dry reverb path. Old projects
and imported presets without the signal-flow revision retain their previous
rendering. Host parameter IDs, automation ranges, sound-source files and preset
identities remain intact.

Filter Level Match measures the filter transfer before the FX, so note dynamics
and reverb/delay tails do not teach it to turn later notes down. It reduces extra
level when opening a filter and never boosts a quiet tail.

Main presents four performance controls: Tone, Body, Width and Space. More reveals
Energy and the extra assignable control. Factory routes are tailored to their
roles. Sample sources bypassing the filter use gentle EQ shelves for Tone/Body;
Width also adjusts the dry stereo sample. Pluck Tone opens the filter while
reducing wet delay/reverb. Factory sample bytes are preserved.

FX open with essential controls; Detail reveals the full module and wet EQ.
Each output rail has an optional Match switch for temporary level comparison:
it learns half a second of active audio and then holds its trim. It is not saved
with presets and clears on a preset change. Switch it off for final gain staging.

Frequency, resonance, drive and detune controls have more useful local travel.
Shift-drag provides ten-times finer adjustment; host automation retains its
original mapping. Modulation keeps drag/drop, signed rings, numerical amount,
polarity and removal, with context-menu bypass/re-enable and control reset.

Ten transient-heavy presets receive gentle parallel compression, and one choir
stab has a steadier vowel window and fuller short envelope. All 300 included
presets install automatically; personal replacements retain
priority. Their measured loudness and peak headroom are reviewed together, with
repeated-note, sustained, chord, register and macro stress scenes. Very transient
sounds can remain quieter to preserve their attacks. See the current sound audit
for actual measurements and validation status.

Installer delivery is currently held for the requested Space Stack FX-rack
integration. Its separate source project is needed; no 0.9.6 Windows installer
has been published.
