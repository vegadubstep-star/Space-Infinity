# SPACE INFINITY 0.9.8 — sound and workflow

- Native LFO, amp envelope and macro assignment into supported realtime SpaceStack FX controls, with a shared modulation inspector.
- Sampler Assist: non-destructive root-note and stereo-loop suggestions, plus original/processed audition.
- Whole-preset comparison retains the edited state when saving during original audition; KEEP chooses a new editing baseline without overwriting a preset file.
- FIT and smaller editor sizes keep the keyboard and envelopes inside the window on scaled Windows desktops.
- Preset-aware Open/Bright, Hold/Snap/Swell/Tail, Body and Space behaviour; targeted bass/lead voicing and wet-return cleanup.
- Original sample PCM, factory identities, user replacements and host parameter IDs remain compatible.
- Disabled LFOs contribute zero modulation in either polarity; the FX inspector reflects summed modulation at parameter limits.
- Preset loading avoids duplicate comparison snapshots, and inactive modulation amounts avoid unnecessary parameter scans.

Sampler Assist suggestions require Apply; uncertain pitch is left unchanged. Convolution kernel preparation controls stay manual rather than continuously rebuilding kernels from an LFO.

Verification and preset measurements accompany the installer in its audit directory.
