# Space Infinity 0.9.28 — candidate 2 evidence, candidate 3 investigation

22 December 2026 UTC. Diagnostic only; **not a release**.

## Verified candidate 2

Run 50921649779, commit 1bc2245eab1c917c012ce2417fc7d2b6c1c87409.
Both native jobs concluded success; downloaded actual evidence ZIPs, verified
ZIP integrity and SHA256 against advertised digests.

| Metric | Windows x64 | macOS arm64 execution (Universal build) |
|---|---:|---:|
| Native regressions | 56/56 | 57/57 |
| Factory audit | 119/119 | 119/119 |
| Measured cases | 832 | 832 |
| Overall median paired p99 reduction | 2.15% | 15.84% |
| 8-note, 16/unison, wave 37 median paired p99 reduction (all scenarios) | 23.66% | 31.67% |
| Equal-full-tail scenario 13 median paired p99 reduction | 17.02% | 29.47% |
| Equal-full-tail median p99 / deadline, before → after | 6.136 → 4.301 | 2.831 → 1.991 |
| All deadline misses before → after | 84,618 → 82,561 | 41,163 → 45,027 |
| Worst candidate p99 / deadline | 8.83 | 11.646 |

Artifact IDs/hashes:
- Windows 17493219234 SHA256 536ec38c79004d5085d422bae7b48f95374e6b591e77d906fa8c030f089d868b
- macOS 17494880410 SHA256 6057b130f023057654308b7d616a9616f73dd60c4c7971a76e646d600cfb3f9c

Scenario 13 holds the same full release policy in both before and after,
retaining peak 24 notes. Windows missed every one of 1118 timed callbacks in
those cases; macOS misses 954→912. 12-second overlapping pads still exceed
deadlines; baseline can cut previously audible release voices through
pressure budgeting, candidate retains them, so ordinary overlap is unequal
work. Do not solve by restoring truncated audible tails. Runner noise and
hardware differences remain; all measurements are offline direct processor
callbacks, not host playback on a reference PC.

All 108 isolated dry-tone tests per platform unchanged. Held wave37 and saw
WAVs exact on Windows; mac saw residual approximately -141 to -149 dB
relative, wave37 exact. Synthetic loop seam peak adjacent step improved
from .09703 to .00456 forward, .09663 to .00456 reverse, RMS within .01dB
on macOS. One-shot maximum adjacent sample step slightly worse; do not
claim all clicks fixed. No subjective listening/FL Studio session performed.

Held 16x2 dry wave correlation ~.994–.999 despite width .9 points to
centre-dominant ensemble weighting; current centre gets 65.5% amplitude
at blend .75, outer 14 taps share 34.5%. A local *additive reference*
energy-balanced weight experiment demonstrated widening (A3, 16 taps,
detune .75, blend .75 correlation .996→.842, mono loss .36 dB), but centroid
rose from ~559 to 679 Hz; not confirmed warmth, not plugin output, and
not integrated. Preserve legacy voicing; evaluate opt-in character and
native loudness-matched captures before introducing any new tonal law.
Clean isolated saw has median off-harmonic energy ~-77 dB vs raw ~-34 dB;
signature saw is already darker (median centroid ~873 Hz vs clean ~1140 Hz).
Off-harmonic energy includes drift/sidebands, does not by itself measure
aliasing. User-reported glassiness remains unresolved.

## Candidate 3 changes and next measurements

Replace the render-wide sample try-lock with a single-consumer triple-slot
immutable latest-value mailbox. Old source explicitly discarded sample
note-ons on lock miss and faded the held sample to silence, resuming on
lock reacquisition. This is a reproducible source hazard, not proof of
the user's specific report. GUI/save operations retain writer-side
serialization; sample asset, SFZ regions, revision and table are published
together. Audio reads a stable front slot until next render chunk;
writer destroys old snapshots off audio thread. Media replacement retains
existing retirement fade; an unrelated lock no longer suppresses MIDI or
sample output. New note/legato after bank revision cannot reuse an old zone.
IR queue is split: still a short nonwaiting try-lock for JUCE convolution
publication. No guarantee of entire callback lock/allocation freedom.
Other risks: GUI keyboard state, host MIDI buffer growth/SysEx, suite/rack
state and convolution internal queues remain to be profiled and audited.

Standalone mailbox test passed optimized GCC, ASan/UBSan and TSan with
300,000 publications, concurrent integrity and live reference checks,
300,001 total destructions, 0 audio-thread destructions. Native processor
integration is pending build/test; new native regression holds writer lock
across sample note-on and compares energy against reference without writer
lock (also checks callback is not blocked/nonfinite). 5s test watchdog is
NOT a real-time deadline criterion.

Also remove two per-note dynamic parameter String constructions; precompact
active legacy dynamic modulation routes at block preparation and do not
copy the 28-element shared modulation array per note when there is no
voice-specific LFO nor envelope route. Original summation order retained.
No change to interpolation, phase, 4x quality, taps, polyphony or audible tails.
Native audio/regression parity remains pending.

Targeted diagnostic workflow compares candidate 2 and 3 on the same runner
in 48000/96000 Hz critical configurations, 64/128/256 buffers, held/overlap,
automation, both oscillator families, FM/warp, FX, sample seams, full tails
and sustained pads. Full 832-case/108-tone matrix retained for next release
validation; targeted mode not used for release, nor considered a substitute.
Then compile a separate instrumented executable (only after normal tests and
119 audit), sampling internal regions once every 127 samples: note dispatch,
modulation, filter control, envelope/pitch, sample path, synth prep, oscillator
A/B, mixer/noise, filter DSP, VCA/color, global prep/post, legacy rack and
overall callback. Raw measurements include clock overhead (local empty
regions ~23ns; measure native overhead), outer totals are nested and must
not be added to sections. This executable must never be released or treated
as comparable deadline benchmark. No workflow overlap or paid service.

Legacy FX source audit: multiband, delay and reverb still update state even
when disabled, partly for re-enable semantics. Measure actual contribution
before bypass changes. Candidate 3 does not change FX behavior or introduce
new tone mode. After profiling, prioritize actual expensive regions, use
targeted tests before another expensive exhaustive build. Full native
release packaging and real DAW testing remain undone. No release ZIP.
