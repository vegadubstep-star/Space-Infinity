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
