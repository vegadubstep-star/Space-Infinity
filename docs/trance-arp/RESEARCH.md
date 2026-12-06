# Classic-trance phrase research and composition brief

The request is for **100 editable arp-pattern presets**, not 100 replacement synth patches. The bank contains 100 written 16-step phrases in 20 reference families. Each has its own pitch contour and articulation, with accents, rests and longer notes across gaps. The factory bank is authored explicitly; the user-facing variation generator is separate.

These are original interpretations of anthem vocabulary, not verified note-for-note transcriptions of the named recordings. The readable manuals, production articles, artist interview text and published analyses below informed the design. Video interview listings were located as further listening references; their audio was not transcribed or auditioned in this environment. Musical resemblance and final preset taste still need listening review.

## What the sources changed

- [Myloops: Programming Trance Arpeggios](https://www.myloops.net/programming-trance-arpeggios-and-rhythmic-sequences): phrase contour, mixed articulation, gaps, velocity accents and passing notes distinguish a composed riff from a plain ascending chord. This led to explicit note lists, per-step velocities/rests, longer notes into gaps and shorter/longer gate recommendations by family. We did not adopt its gear, mastering or host-export claims.
- [Ferry Corsten interview, EDM Tips](https://edmtips.com/ferry-corsten-interview/): the readable interview summary stresses a dominant melodic layer and clear arrangement; its chapter list identifies velocity/filter groove and the Carte Blanche creation discussion. This informed the split between the four related but distinct uplifting families, rather than adding more unison to every phrase.
- [Charlie May interview, A Strangely Isolated Place](https://www.astrangelyisolatedplace.com/blog/2026/10/19/the-art-of-showing-up-and-happy-accidents-charlie-may-on-three-decades-of-electronic-music): Xpander developed from an earlier Spooky live riff and went through several versions. The design takeaway is a recognisable recurring cell with an answering contour, not an assertion that its original riff was a factory arp preset.
- [Cosmic Gate interview, Electric Vibes](https://www.electricvibesusa.com/news/2017/10/25/interview-cosmic-gate-chats-on-materia-more-tour-comes-to-schimanski-nyc-1028): the artists distinguish Exploration of Space's melodic approach from their harder kick/bass material. The Cosmic Engine family therefore uses root pulses with melodic answers, rather than treating all hard trance as random chromatic stabs.
- [Binary Finary interview, EDM Identity](https://edmidentity.com/2017/06/05/featured-interview-binary-finary/): the artists emphasise melody and driving bass as central to their idea of trance. Millennium Lift phrases use directed ascent and return, keeping a strong melodic identity.
- [Balearic trance history with artist interviews, DJ Mag](https://djmag.com/features/search-sunrise-history-balearic-trance): Three Drives, Solarstone and other interviewees describe the atmosphere and instrumentation around the late-1990s scene. The Balearic families leave space and use softer articulation; this is a compositional interpretation, not a sourced claim about exact MIDI notes.
- [Hooktheory: Carte Blanche](https://www.hooktheory.com/theorytab/view/veracocha/carte-blanche): its community transcription identifies B-flat minor, a broad melodic range and loose syncopation. White Horizon uses minor-key leaps and passing-note returns. This analysis is community supplied, not an official score.
- [Hooktheory: Greece 2000](https://api.hooktheory.com/theorytab/view/three-drives-on-a-vinyl/greece-2000): its community analysis identifies G-sharp minor, diatonic material and syncopation. Aegean Circuit uses minor intervals and displaced answers; the Balearic category does not imply major tonality.
- [u-he Hive manual, pp. 47–49](https://u-he.com/downloads/manuals/plugins/hive/Hive-user-guide.pdf): note division, swing, octave order and restart behaviour informed the controls and timing tests. Strict host alignment and key restart are separate modes.
- [Ableton Arpeggiator reference](https://www.ableton.com/en/manual/live-midi-effect-reference/): held-chord operation, note order, gate, hold and distinct random behaviours informed the interaction model. Here, randomisation is a repeatable **edit to a saved phrase**, so pressing Generate does not force a permanently changing melody.
- [Roland JP-8000 official manual index](https://www.roland.com/global/support/by_product/jp-8000/owners_manuals/): hardware context and further reference. No exact proprietary RPS pattern, original factory MIDI or undisclosed algorithm was extracted.

Further original-artist interview listings located: [Benno de Goeij on Airwave](https://www.youtube.com/watch?v=fRIE0x7XLFI), [Jam El Mar on Stella](https://www.youtube.com/watch?v=jd0NFWSsiuk), [Ferry Corsten on Carte Blanche](https://www.youtube.com/watch?v=VjasJOVVmJs), [Kid Paul on Cafe Del Mar](https://www.youtube.com/watch?v=ytsY9fl_8lU). These are research/listening leads, not claimed audio-analysis evidence.

## Reference families

Each family has five individually written phrases: Flight, Answer, Afterglow, Lift and Resolve. Names inside the synth are influenced names, not the original artist/track names.

| Infinity family | Anthem reference | Design translation |
|---|---|---|
| Sky Current | Rank 1 — Airwave | Open leaps, elevated answers, sustained lift |
| Celestial Arc | Gouryella — Gouryella | Root/fifth/octave framework with upper passing notes |
| Northern Fire | Gouryella — Walhalla | Repeated lower anchors and climbing answers |
| White Horizon | Veracocha — Carte Blanche | Minor rising cells, wide answering leaps, gaps |
| Azure Return | System F — Out Of The Blue | Clear repeated cells with octave punctuation |
| Signal Dominion | Push — Universal Nation | Repeated-root insistence and spacious interval answers |
| Distant Signal | Push — Strange World | Broader wistful contours and sustained responses |
| Orbital Cascade | Sasha — Xpander | Interlocking cells with a changing high-point response |
| Sunset Glass | Energy 52 — Cafe Del Mar | Rounded minor contours with space for delay |
| Aegean Circuit | Three Drives — Greece 2000 | Repeated pluck cells and displaced minor-key answers |
| Silver Filament | Cygnus X — Superstring | Alternating upper/lower registers and insistent returns |
| Amber Orbit | Cygnus X — The Orange Theme | Thematic contour with descending resolution |
| First Light | Age Of Love — The Age Of Love | Sparse hypnotic cells and delayed replies |
| Millennium Lift | Binary Finary — 1998 | Directional ascent with an octave-height payoff |
| Halo Runner | Paul van Dyk — For An Angel | Propulsive short cells and a rising response |
| Coastal Memory | Chicane — Saltwater | Restrained minor phrases and breathing space |
| Dream Lantern | Robert Miles — Fable | Longer dream-trance contours and gentle answers |
| Desert Spark | Darude — Sandstorm | Staccato repeated notes with short interval bursts |
| Cosmic Engine | Cosmic Gate — Exploration Of Space | Pulsed lower anchor plus a melodic answer |
| Steel Sanctuary | Jam & Spoon — Stella | Interlocking early-trance cells and modal colour |

The table describes our compositional intentions. It is not evidence that every named recording uses an arpeggiator or the same scale as its inspired phrase. The actual scale and note data of every Infinity phrase are recorded in `AUTHORED-PATTERNS.json` and shown by tonality in the arp editor.

## Curation

The 100 explicit contours are in `scripts/trance-arp/author_bank.py`; running it writes the reviewable JSON and the identical compiled pattern bank. It does not make the factory bank by calling the runtime generator. Exact pitch/rhythm fingerprints, including transposition-normalised ones, are checked. A separate audit flags pairs sharing at least 75% of pitch/rest positions; two close pairs were rewritten. These structural checks do not establish perceptual uniqueness or substitute for auditioning.
