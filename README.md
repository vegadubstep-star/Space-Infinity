# INFINITY / SPACE INFINITY

Native JUCE Windows x64 synthesizer for FL Studio. The VST3 keeps its existing
**SPACE INFINITY** host identity. The current design uses the INFINITY wordmark,
authentic Orbital Trance branding and the supplied SpaceStack's graphite,
silver, cyan and multicolour hardware design.

Current refinement branch: **codex/sound-usability-20261203**.

[Current factory-bank reset](docs/init-only/README.md): Init only while the replacement
song-inspired bank is prepared. Personal presets and saved projects are retained;
no updated installer has been released.

[Physical waveform, FM and voice-modulation refinement](docs/hundred-sound/README.md)

[Custom wavetable, sub and modulation-path refinement](docs/wave-paths/README.md)

[Analogue precision and oscillator quality refinement](docs/analogue-refinement/README.md)

[4× processing and filter/unison development pass](docs/fourx-sound/README.md)
continues the sound work; no updated installer is released.

[6 December development sound audit](docs/sound-quality/README.md): 500 native
sound scenarios, sampler-fidelity and periodic-loop corrections, and 35 measured
level refinements. Windows/FL Studio verification is pending and the updated
installer remains held. [Serum 2 sound-capability comparison](docs/sound-quality/SERUM-COMPARISON.md).

[0.9.7 SpaceStack integration](docs/UPDATE_097.md) embeds the supplied standalone
suite's native 16-slot rack and all 15 effect engines. Its original module controls,
graph editors, chain presets, A/B and undo remain available inside Infinity.

[0.9.6 Sound & Play preview](docs/UPDATE_096.md) improves dry signal fidelity,
filter level compensation, performance macros, modulation adjustment and FX
Quick/Detail views. Its 300 presets are reviewed with native audio renders;
see the [measurement method](docs/sound-usability/METHOD.md). The preview is
separate from the published release.

[Download the verified public 0.9.5 Windows installer ZIP](https://github.com/vegadubstep-star/Space-Infinity/releases/download/v0.9.5/SPACE_INFINITY_0.9.5_Windows_x64_Installer.zip).

Close FL Studio, right-click the ZIP and **Extract All**, then run
**SPACE_INFINITY_0.9.5_Windows_x64_Setup.exe**. All 300 selected sounds plus Init
load automatically; no bank import is needed. Personal replacements are preserved.

[0.9.4 Curated 300](docs/CURATED_300_UPDATE.md) records the previous bank curation,
sample-onset review and browser overhaul.

- [0.9.2 browsing and sample-glide fixes](docs/BROWSING_SAMPLE_GLIDE_092_UPDATE.md): BANK single-click loading, arrows following the grouped selector from the loaded sound, sample portamento across note gaps in Mono, and edit panels that close on preset/page navigation. All native/Windows tests and the public installer ZIP are verified.
- [0.9.1 researched preset update](docs/STUDIO_RESEARCH_091_UPDATE.md): 90 existing factory sounds refined across bass, hard-trance leads, plucks, airy pads and acid. Native and Windows tests pass; measured levels cover macro extremes and both engine modes. The public installer ZIP is independently verified.
- [0.9.0 filter, sampler and lead update](docs/CHARACTER_FILTER_SAMPLER_090_UPDATE.md): 15 filters with a live response graph, stereo granular/loop blending, sampler octave fix, Voice Life, A → B transitions, larger controls, 20 new leads and seven stronger existing leads. Windows/native checks and the published installer ZIP are verified.
- [0.8.0 sound-bank and waveform update](docs/TRACK_READY_080_UPDATE.md): 52 oscillator families, six steady choir/hybrid sources, revised factory160 and separate Heritage200, and peak calibration.
- 160 authored trance / 90s German hard-trance sounds plus Init, with revised acid, airy pads, choir ensembles and varied leads. Previous factory presets removed; user-saved presets remain available.
- Live loaded-sample/processed-output waveforms, trim/reverse and sample import.
- Dedicated 20-mode distortion, editable preset name/creator/tags, local factory replacements and hybrid creation.
- Expanded single/multiband dynamics, stereo/Ping-pong/Tap delay, shaped convolution, seven-band EQ with filter/slope choices.
- Frequency-selective sidechain/pumping and trance gate with 15 editable patterns.
- Native oscillator/filter/envelope/modulation controls, wavetable synthesis and stereo sampler/granular engines.

See [stronger 0.7.0 distortion](docs/DISTORTION_DRIVE_UPDATE.md), [Heritage 200 additional bank](docs/HERITAGE_200_UPDATE.md), [0.6.3 bass update](docs/BASS_VOICING_UPDATE.md), [0.6.2 acid cutoff fix](docs/ACID_CUTOFF_UPDATE.md), [0.6.1 acid, bass and choir changes](docs/ACID_BASS_AND_CHOIR_UPDATE.md), [0.6.0 sound and workflow changes](docs/CREATIVE_WORKFLOW_UPDATE.md), [level and control changes](docs/CONTROL_AND_LEVEL_UPDATE.md), [studio features](docs/STUDIO_FEATURES.md), [factory bank status](docs/STUDIO_FACTORY_BANK.md), [testing instructions](docs/TESTING_STUDIO_BUILD.md), and [native interface screenshots](docs/HARDWARE_INTERFACE.md).

## Windows build

Requires Visual Studio 2022 Desktop C++ workload, CMake and Git. From the project root in PowerShell:

```powershell
.\scripts\build-windows.ps1
ctest --test-dir native-vst3/build -C Release --output-on-failure
```

For an installer/archive, install Inno Setup 6 and run `scripts/package-windows.ps1`. GitHub Actions also builds, tests and packages the Windows x64 outputs on branch pushes. Use the result for the exact commit you checked out; a running workflow is not a successful Windows validation. FL Studio routing, compatibility and listening tests remain separate host checks.

The [test guide](docs/TESTING_STUDIO_BUILD.md) explains where to download the installer and how to exercise the new features. Existing user presets and project parameters are retained. The previous factory bank is retired; Restore Factory restores the 160 current factory entries. See [Skywave Pad](docs/AIRWAVE_PAD.md) for voicing, LFO bypass and long-envelope controls, and [new trance leads](docs/TRANCE_LEADS.md) for the eight leads.

See [groove bank additions](docs/GROOVE_BANK.md) for the new rhythmic, bass and house patches.

See [further melodic interpretations](docs/ANTHEM_BANK.md) for the newest leads, arps and performance controls.

[Save As and material finish](docs/SAVE_AS_AND_MATERIALS.md): BANK → SAVE AS... writes a portable `.sipreset` to your chosen folder. The updated interface uses deep violet anodised metal, brushed knob caps and smoked displays.
