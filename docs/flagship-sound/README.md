# Sound refinement for 0.9.10

This pass improves existing signal paths rather than adding more synthesis
features. The public 0.9.9 installer is unchanged. A branded 0.9.10 test installer has
passed Windows installation/removal, binary parity and ZIP/content checks;
[delivery proof](WINDOWS_INSTALLER_DELIVERY.json) records its source and hashes.
Owner DAW listening remains pending.

- **Sample fidelity:** a fixed 16-tap polyphase reader improves fractional-pitch
  interpolation and suppresses pitched-up aliases. Shared stereo kernels keep
  channel balance. Sustain-loop fixes preserve the attack, honour the sustain
  start and complete the crossfade before wrapping.
- **Filter body:** the new sound revision uses a 3 Hz rather than 10 Hz character
  coupling corner. Ladder resonance compensation retains more low-frequency
  body. The ladder and acid displays now use their actual small-signal transfer
  equations; nonlinear drive remains dependent on input level.
- **Drive feel:** logarithmic pre-filter drive and post-filter saturation give
  a gentler low range, exact zero bypass and useful full travel. The acid
  circuit retains its own internal drive response.
- **CPU:** exact coefficient/pitch reuse removes repeated work. No coefficient
  quantisation, reduced modulation rate, dropped voices or reduced 4× core
  processing is introduced. In 18 local benchmark scenes, the final cache
  changes preserve the previous refinement stage's exact audio hashes.
- **Bank polish:** all 400 final state payloads have native render evidence.
  Four reference-level outliers were adjusted. A fifth preset, Veldt Signal,
  received a quieter glass choir, stronger string-resonator body and slower
  swell, then a fresh level adjustment. This resolves the measured similarity
  flag with Runlight Atmosphere without deleting either sound.
- **Usability:** clearer VOICE LIFE and NOTE MORPH labels and drive guidance,
  plus the [player guide](PLAYER_GUIDE.md). Existing fine adjustment, typed
  units, envelope graphics and modulation gestures remain available.

Older projects and personal replacements select their original sound path.
Untouched 0.9.9 factory files update through their known fingerprints; owner
sound changes and metadata edits remain intact. All 10,541 host parameter
IDs, names, ranges, defaults, choices and ordering are unchanged.

## Evidence and limits

The local suite passes 37 regressions, with refreshed core/cache checks.
[Windows validation](WINDOWS_VALIDATION.json) passes all 38 native regressions,
the waveform probe and the host-parameter inventory comparison.
The final engine audit passes 445 cases, including 200 original-state cases
whose left/right audio hashes match the baseline. The factory audit covers
1,824 performances, including OPEN endpoints, continuous sweeps and macro/
chord extremes. Nine representative sounds pass 45.5-second repeated-note
checks. The sample reader also passes AddressSanitizer/UndefinedBehaviorSanitizer.

The exact-cache benchmark compares the sampler refinement stage with the
final cached stage: one baseline run and two final runs on a shared 2-vCPU
Linux environment. Its median callback reduction is about 10.4%, with results
varying by scene. This is not a whole-release speed comparison against 0.9.9
or a guarantee of DAW performance. See [the measurements](PERFORMANCE_COMPARISON.json).

Full-bank tone renders preceded final exact acid-coefficient memoisation.
Forced-recalculation tests verify identical circuit output, and 18 native
scene hashes verify unchanged integrated audio after that optimisation.
Every edited final preset was re-rendered and matched to its payload hash.

The similarity scan has no pairs above both 0.995 cosine thresholds. This
does not establish perceptual uniqueness. A [matched-level listening tool](../../scripts/flagship-sound/listening_pack.py)
prepares owner comparisons; musical approval and independent real-DAW testing
remain separate steps. Follow the [beta checklist](BETA_CHECKLIST.md).

`VALIDATION.json` records native Windows CI separately from owner DAW listening.
Files named `WINDOWS_099_*` elsewhere describe the previous release and are
not evidence of a new installer. No hardware-identical or artist-identical
sound claim is established by these tests.
