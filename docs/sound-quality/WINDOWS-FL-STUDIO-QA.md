# Windows / FL Studio verification — pending

The cloud workstation used for the 500-scenario audit is Linux. These host checks have not been performed and are not included in its pass count. Keep the installer held until the owner requests a Windows build and the host checks can be completed.

1. Load the VST3 in a fresh FL Studio project and confirm all 300 sounds plus Init appear without import.
2. Compare a known WAV externally and through a clean sampler import at the same root pitch and gain. Check the low-frequency balance, stereo channels and reported plug-in latency. Resampling means a complete null is not expected.
3. Repeat at 44.1, 48 and 96 kHz and small/large audio buffers. Confirm playback and MIDI remain aligned with plug-in delay compensation.
4. Play overlapping sample notes in Mono and Legato, gliding both up and down. A new phrase after silence should start on its own pitch.
5. Play raised-octave periodic bass loops with loop fade enabled. Check that the note stays tuned and transitions have no click.
6. Automate cutoff, resonance, drive, macros and gain during notes. Save/reopen the project; compare automation, sample payloads and preset state.
7. Compare the held-note and repeated-note levels, including sustained on-segments of deliberately gated presets. Check the master and each FX output meter.
8. Test preset navigation, menus, sampler/oscillator switching and floating editors at Windows display scales from 100–200%. Record any controls or popups left visible in the wrong page.
9. Render real basslines, leads and chords with the intended track arrangement. Approve character, timbral distinctions, ambience and mix placement by listening; numerical checks do not replace that step.
