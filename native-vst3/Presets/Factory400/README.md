# INFINITY Factory 400

The new core library installs automatically on first launch. Init remains a
separate starting point. The 400 sounds appear in contiguous Bass, Leads,
Plucks, Pads, Stabs, Instruments and Arps sections; tags narrow these to styles
and sources such as Makina, choir, organ, piano, guitar and acid.

| Section | Sounds |
| --- | ---: |
| Bass | 75 |
| Leads | 95 |
| Plucks | 80 |
| Pads | 65 |
| Stabs | 35 |
| Instruments | 35 |
| Arps | 15 |

Piano, synth, lead, bass and pad roles are separate presets. The 15 arp sounds
include ten Makina phrases and five trance phrases; their notes, rests,
velocities and timing remain editable. The existing 100 arp-pattern library
is retained.

OPEN on suitable leads/plucks raises cutoff and sustain while reducing wet
delay/reverb. BODY adds restrained input warmth. SPACE controls filtered wet
tails; bass patches use LENGTH instead. Play bass rhythms yourself—bass
presets do not run an automatic sequence.

Use Edit / Save to set your creator name and tags, save to another folder, or
replace a sound in your library. Saved edits and older projects are preserved.
The 0.9.10 bank uses the refined sample/filter/drive path. Untouched 0.9.9
factory sounds update automatically; your replacements and metadata edits
retain their saved state and sound. See the sound-refinement validation in
`docs/flagship-sound` for the measured checks and remaining listening stage.
Use **PRESET FX** to edit a factory sound's processing; **FX RACK** adds the
standalone-suite effects after that processing.
Factory guitar presets share one embedded, licensed 48-recording acoustic
instrument; exported user presets include the actual recordings for portable
recall. No manual sample import is needed for any factory sound.

`Recipes.json` is the public, original patch source. Rebuild with:

```
python scripts/anthem-bank/build.py native-vst3/Presets/Factory400/Recipes.json native-vst3/Presets/Factory400/Infinity_Factory_400.zip --factory-resources
```

Recording-reference notes are private owner documentation and are deliberately
excluded from the public library and installer. These are inspired sound
designs, not endorsed or verified identical copies of other instruments or
recordings. Native measurement reports describe their reference performances
and engineering limits; producer listening remains the final mix judgement.
