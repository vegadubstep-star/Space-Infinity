# Serum 2 and Infinity — sound comparison limits

6 December 2026, Infinity development source after the 500-scenario sound audit.

The uploaded manual itself was not located among the accessible attachments, local files or connected search results. The earlier [manual audit](../SERUM2_FEATURE_AUDIT.md) points to [Xfer's official Serum 2 User Guide](https://xferrecords.com/manual/serum-2/docs). The current PDF served there was retrieved and read for this comparison. The older feature audit describes an earlier Infinity version and must not be treated as a current feature inventory.

**The manual establishes capabilities, not which instrument sounds better. No level-matched Serum 2 reference renders were available for this pass.** Infinity's 500 measurements compare its own output with known signals and its previous implementation, not with Serum.

| Area | Serum 2 documentation | Current Infinity and sound implication |
|---|---|---|
| Sound sources | Three main oscillators; wavetable, multisample, sample, granular and spectral engines (pp. 28–38). | Two main wavetable oscillators, sampler/granular source modes, a hybrid oscillator layer, sub and noise. No equivalent spectral resynthesis engine. The range of complex timbres is narrower. |
| Wavetables | Up to 256 frames, 2048 samples per frame (p. 38). | Custom tables store up to 64 frames of 512 points. More source detail and more morph frames are available in Serum; this does not make a basic sine or saw automatically better. |
| Quality | Describes alias suppression in oscillator playback (p. 37); Draft/High/Ultra use 1×/2×/4× oversampling (p. 319). | The subsequent [4× development pass](../fourx-sound/README.md) upgrades core voice processing to 4×, retaining base-wave edge correction. The subsequent [analogue refinement](../analogue-refinement/README.md) extends the existing Clean VCO setting to harmonic-rich original/303 families and scanned basic frames, and improves filter-state precision. The [wave-path pass](../wave-paths/README.md) also covers triangle/sub playback, cached custom tables, larger-frame import filtering and direct WT-position smoothing. Full FM/warp and imported paths still need broader testing against reference audio. The earlier audit’s 4× peak meter was measurement; the follow-up separately upgrades actual synthesis processing. |
| Unison | Detune spreads extra voices; 75% Blend gives equal voice levels (p. 48). | Similar operating controls, independently written distributions and gain compensation. Matching knob positions cannot establish the same width, beating or transient. |
| Sample and granular sounds | Separate sample, multisample and granular engines offer different sound-manipulation workflows (pp. 58–103). | The refined fidelity path preserves measured bass and reduces upper-frequency loss; smooth periodic loops keep their pitch. These are demonstrated improvements within Infinity, not evidence of superiority to Serum's playback. |

## What that means musically

Classic supersaws, plucks, offbeat basses and resonant acid tones are within Infinity's design scope. Their character depends on oscillator spectra, phase relationships, filter behaviour, envelopes, gain staging and effects. Infinity has dedicated nonlinear ladder/acid filters and coupled controls for warmth, drift and voice variation. Those are independent models; they are not evidence of a measured hardware clone or of warmer sound than Serum.

The strongest current conclusion is that **Infinity's sampler has improved, its tested presets have useful peak headroom, and Serum remains the broader sound-design architecture**. A claim of equal or better audible quality needs direct reference recordings. It cannot follow from a similar interface, a longer control list or a passing internal test suite.

For an honest A/B, use identical MIDI and source material, match perceived loudness, and begin dry. Compare single saw/sine, unison saw, filter sweeps, FM/warp at high pitches, imported bass samples, and wet patches separately. Match actual pitch spread, decay and filter response rather than knob percentages. Then compare in mono and in a track. This separates differences in the sound engines from preset choices and loudness bias.

The subsequent [physical-wave and modulation pass](../hundred-sound/README.md) authors 102 revised frames across six basic families, adds instantaneous-bandwidth selection for warped carriers, and improves per-voice WT modulation, granular gain continuity and analogue bass retention. Its 27 rendered warp fixtures improve 25 of 26 eligible unwanted-energy comparisons; this remains an internal comparison rather than a Serum A/B. The immediate priorities remain demanding warp cases, musical filter/drive response and comparative listening to factory-preset articulation and mix placement. This comparison releases no installer.
