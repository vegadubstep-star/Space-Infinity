# Factory 400 validation for Infinity 0.9.13

The factory library contains 400 sounds plus Init, grouped as Bass, Leads,
Plucks, Pads, Stabs, Instruments and Arps. The bank, recordings and table data
are embedded. There is no bank or sample-folder import step. The owner's
private inspiration and source guide is delivered separately.

The selection retains 308 native factory designs and introduces 92 reviewed
reconstructions or playable recording captures. These comprise 37 uploaded
Serum programs with resolved resources and supported routes, 34 MS-20 program
interpretations without unsupported patch-panel cables, and 21 recording
captures. Other uploaded formats and programs with unresolved resources are
excluded from this selection. Infinity's filters and effects are its own
implementations; source-engine or audio-identical reproduction is not claimed.

Selection compares three performances at a matched fundamental: dry sound,
normalised amp envelope, and open filter. A candidate is considered too close
when its weighted spectral cosine exceeds .985, dry/body comparisons exceed
.98, bright comparison exceeds .99, and envelope cosine exceeds .995. Distinct
editable arp phrases may share an underlying instrument. The final full-FX
comparison is reported separately, rather than treating a shared ambience
spectrum as proof of an identical core voice. Numerical screening does not
replace individual listening.

Every final state is rendered directly at 48 kHz with repeated or sustained
notes and full-macro chord/bass stress at velocity 127. All six controls also
receive independent endpoint renders and fresh-instance repeatability checks.
Pad overlap tests use 20 four-note chords at velocity 100, 128-frame blocks,
with real VCA tails overlapping. Reports identify the exact input state,
frozen bank, audit executable and raw report hashes. A shipping wrapper may
add upgrade fingerprints, but all 400 sound-state payloads must remain byte
identical to the native input.

Post-FX gain calibration considers pre-safety peaks, reconstructed 4x true
peaks and the measured control/chord scenes. Its clean reference target is
-0.8 dB, below the output detector's onset. It preserves the voice, filter,
effect and route settings. Assigned Trim is adjusted only where its entire
route range remains unclamped. Final-state audio is rendered again after
calibration; predicted levels are not presented as measured audio. Peak
headroom takes priority over exact equal-LUFS matching across different crest
factors. No finite set of reference performances guarantees headroom for every
possible automation, MIDI part or added effect.

Fifteen overly closed lead/pluck interpretations load with a more useful OPEN
position. Their measured OPEN gain compensation limits large volume jumps
while retaining the darker source colour at zero. These changed states receive
their own direct final audio checks. Unchanged states retain evidence only when
their complete payload bytes match the frozen native input.

The factory pad revision limits normal VCA release to 350 ms, disables x3,
and budgets at most four active native oscillator unison reads. Authored
chorus and reverb retain the stereo tail; sampler roots, start positions and
recordings are preserved. The engine retains its 4x processing. Native CPU
ratios and before/after scopes are recorded explicitly and are not FL Studio
percentages or cross-machine guarantees.

`NATIVE_RENDER_AUDIT.json.gz`, `PAD_CPU_AUDIT.json.gz`, `FINAL_LEVEL_REVIEW.json`
and `VALIDATION.json` contain this revision's measurements. Six-control
measurements are also in the preset-refresh evidence. Historical 0.9.9 and
0.9.10 evidence retains its original provenance. Windows validation and real
installer upgrade/install/uninstall results are added by the packaging run for
the delivered commit. Owner FL Studio listening remains an acceptance step.

Released plug-in identifiers, installed bundle location and the first 10,548
host parameter definitions are retained. Seven appended controls bring the
count to 10,555. Existing projects retain their released expression response;
the new factory bank and Init select the revised velocity/analogue response.
User preset edits and recordings survive factory refresh and installation.
