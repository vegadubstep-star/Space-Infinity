# Infinity 0.9.14

A new factory bank and a focused sound-engine revision.

- 60 newly authored sounds replace the untouched old factory bank: 18 trance leads, 10 Makina leads, 8 stabs, five pianos and 19 other instruments.
- The concert/dream pianos use 33 recordings across 11 key zones and three velocity layers. The intimate piano uses the soft strikes, and the rave piano uses a separate digital-piano recording set. Harp, flute, oboe, marimba and pizzicato cello use their own recordings and key maps. Nylon guitar retains its existing multi-zone recording set.
- New unison voicing retains more body as voices are added. Width compensation avoids treating a level jump as extra width. A gentle circuit curve clears overlapping low mids, adds restrained upper sparkle and narrows only the lowest stereo side energy.
- Long exponential envelope segments use a numerically verified recurrence. Basic saw voices take a shorter rendering path with the same anti-alias correction. Modulation reads use an indexed route list instead of scanning every route for every parameter.
- During heavy overlapping polyphony, the engine fades the quietest released notes over 12–80 ms when their oscillator budget is exceeded. This performance protection also applies to older presets. Held notes are not selected by that budget. Four-times synthesis oversampling is retained.
- Held-chord mode is selected for new sounds. It follows the pitch classes of the chord while retaining the phrase's octave contour. Old project snapshots retain their previous voicing and arp behaviour.
- All six performance controls have assigned roles. Piano controls include Tone, Touch and Body; the trance Open controls raise the filter and sustain while reducing some wet clutter.
- The same branded installer identity replaces the earlier installation. Personal edits, saved files and project snapshots are retained.

These are inspired sound designs, not claims of bit-identical recreations of named recordings or proprietary instruments. See FACTORY_60_GUIDE.md for the full list, macro roles, source notes and recording credits.

The final local audit covers 1,254 audio scenes, all 360 individual macro endpoints and 180 core-tone views. The highest measured reconstructed output peak is about -0.79 dBTP. Stereo balance and mono checks passed their documented screening limits.

In the isolated 48 kHz / 128-frame cloud benchmark, the median of 18 reference workloads used about 9% less processing than 0.9.13. The heavy repeated-chord test used about 41% less processing with adaptive release management enabled. This comparison retains 4x synthesis oversampling. High held-note/unison counts can still be demanding; the release budget specifically fades quiet released notes under pressure.
