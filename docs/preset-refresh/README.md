# 0.9.12 refresh validation

The source bank contains exactly 400 sounds, in Bass, Leads, Plucks, Pads,
Stabs, Instruments and Arps sections. User replacements retain their stable
factory IDs and the installer preserves edited factory files and user assets.

The supplied recordings were analysed for onset, pitch, sustain and similarity.
There are 73 mapped instruments across 142 recordings and 32 embedded resource
packs. The new resources are installed automatically; importing a separate bank
is unnecessary. Source-file attribution is recorded in the sample provenance
document; renaming a recording does not change its licence.

The owner-designed Serum patches are interpreted using Infinity's own engines.
Embedded wave data is retained where available, but filter, warp and effect
models differ. The private translation mapping is not part of the public bank.

The raw refreshed bank was measured in 800 native renders: repeated notes or
sustains, plus chord/macro stress. Flagged similarity pairs were rebuilt
with separate architectures and re-rendered. No remaining pairs exceeded both
0.995 spectral and envelope cosine similarity. This is a review screen, not a
claim that automated measurements replace listening.

Calibration uses category loudness references alongside pre-safety and 4x
reconstructed peaks. Percussive sounds with larger crest factors can remain
below the category's integrated-loudness target to preserve headroom. Final
maximum-velocity renders and 12 macro endpoint/sweep cases passed: 848 measured
shipping performances, with both pre-safety and reconstructed peaks below
clipping. The final payload hashes are recorded in the factory-bank audit.

Main saturation now compares stereo-linked pre/post power and attenuates excess
gain. A standalone check covers 100 rate/amplitude/drive combinations, exact
zero bypass and retained harmonics. Matching concerns average power; it does
not promise sample-identical transients or identical perceived loudness for
every source.

Unison still renders at 4x quality and retains the requested voice count.
Unwarped taps share bandwidth calculations; muted taps advance phase without
rendering inaudible samples. The cache regression compares two oscillators and
four-note chords at 1/4/8/16 voices, with numerical audio parity. CPU figures
must be measured without competing builds or rendering jobs and are specific
to the test machine, not FL Studio percentages.

The native UI checks cover popup bounds, opaque backgrounds and top-layer
ordering; removal on close; readable and remembered help; early LFO shape
editing with zoom; modulation precision; and note continuity through parameter
gestures. An actual FL Studio session still needs owner testing.
