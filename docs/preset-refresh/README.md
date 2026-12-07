# 0.9.12 refresh validation

The factory bank contains exactly 400 sounds in Bass, Leads, Plucks, Pads,
Stabs, Instruments and Arps sections. The installer embeds the bank and its
recordings, with no separate import. Existing personal edits and samples are
preserved during upgrades.

There are 73 mapped instruments across 142 recordings and 32 resource packs,
plus 77 interpretations of the owner's Serum patches using embedded table data
and Infinity's own engines. Original models and audio-identical recreations
are not claimed. Source attribution remains in the provenance files; renaming
a recording does not change its licence.

## Actual audio checks

All 400 authored states were tested with a repeatable baseline and all six
performance controls individually: 2,400 control renders and 800 baseline /
repeat renders. Ineffective assignments on bypassed filters, disabled voices
and coherent unison stacks were repaired and rechecked. Twenty-eight quiet
leads now load with a more useful saved OPEN setting; turning it down still
recovers their darker articulation. Two newly exposed similar pairs received
distinct oscillator treatments and fresh audio checks. Each consolidated row
has the SHA-256 of the exact native state used in its test.

Calibration changes only post-FX reference / trim gain and descriptive text.
A separate XML comparison proves that the tested sound settings and modulation
routes are unchanged. Those authored-control measurements are retained with
their own input hashes; they are not relabelled as final shipping audio.

Every final shipping state was then rendered at maximum MIDI velocity with
repeated notes or sustained notes and all-macro chord / bass stress. Twelve
OPEN controls also received endpoint and continuous-sweep checks: **848 final
shipping performances**, with no invalid audio or clipping flags. The largest
pre-safety peak was 0.889828; the largest 4x reconstructed
true peak was 0.922907
(-0.70 dBTP).

The final 400 reference performances produced no pairs exceeding both 0.995
spectral and envelope cosine similarity. This screens review candidates; it
is not a substitute for listening. Category loudness references are balanced
against peak headroom, so percussive sounds with larger crest factors can
remain below their category's integrated-loudness target.

## Engine and workflow

All 65 pads ship with long x3 envelopes disabled and release at most 0.75 s.
Unison still uses the requested voice count at 4x core processing. Shared
bandwidth calculations and skipped zero-weight taps reduce redundant work;
a native regression compares both oscillators and four-note chords at
1 / 4 / 8 / 16 voices for numerical parity. An additional silent-phase
optimization produced identical stereo output hashes in eight full chord
workloads. Measured pad workload reductions from the previous bank were
61–71% across seven examples, including shorter preset tails and the engine
changes. These are native workload timings, not guaranteed FL Studio CPU
percentages. The individual results and comparison scope are included.

Main saturation uses stereo-linked input / output power to attenuate excess
level without boosting silence. The standalone checks cover 100 combinations,
zero bypass and retained harmonics. The delay repeat shaper has 35 rate, bypass,
length, shape, ping-pong and smooth-opening checks up to 768 kHz internally.

The workflow checks cover popup bounds and closure, help contrast, saved help
preferences, note continuity through gestures, precise modulation amounts,
early LFO editing, simple noise/sub plucks, gate patterns and state recall.
An actual FL Studio session and independent producer listening remain owner
acceptance checks. Windows and installer status is recorded separately by the
verified packaging workflow for the exact delivered source commit.
