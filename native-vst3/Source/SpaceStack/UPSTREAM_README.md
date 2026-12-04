# SpaceStack 0.6 | modular stereo effects rack

A fresh instance passes audio unchanged. Click + ADD FX to append any of the 15 effects. Repeat any module. Audio flows from top to bottom. Drag a module header onto another row or use Up and Down. Resize vertically or scroll for long chains. Remove deletes that copy. Moving preserves its settings and slot number.

The implementation reserves 16 slots for stable host automation IDs. Automation prefixes S1, S2 etc. identify slots independently of position. Removing a module frees its slot. Clear old host automation before reusing a deleted slot. The host may list parameters for unused slots. No global factory presets. Saved projects store order, settings and embedded external responses per Convolve. Back up older projects before migration. Legacy host automation IDs have changed.

The Linux VST3 has been built locally. Windows and FL Studio acceptance remain outstanding. See AUDIT.md for evidence, limitations and migration notes.

## Build
On Windows install Visual Studio 2022 Desktop development with C++, Git and CMake 3.22+ on PATH. Extract the ZIP to a short writable path and run Build-Windows.bat with internet access for JUCE 8.0.6. Copy the resulting SpaceStack.vst3 bundle into C:\Program Files\Common Files\VST3 and scan in FL Studio. Check JUCE licensing before distribution.

Run Check-Windows.bat with the same prerequisites for the optional JUCE integration check. It builds a console test, creates the rack and panels, exercises project-state recall and writes PNG captures to Screenshots. It does not load the VST3 in a DAW. The manual Windows workflow also attempts this check before packaging the plugin.

## Using the rack

Chains opens saved .stack files. Save into Documents/SpaceStack/Chains for direct menu access. Restore rack before last load keeps one in-memory snapshot while the editor stays open. Each right-hand strip controls bypass and gain. Alt-click bypass applies that state across the rack. Green runs up to −6 dBFS, yellow continues to full scale and red latches on a sample at or above 0 dBFS. Click the meters to clear. Clip guard is optional sample clipping, with no intersample guarantee.

Delay and Reverb have secondary tone pages. Drag the repeat graph vertically for feedback. Drag reverb horizontally for pre-delay and vertically for decay. Phaser and Flanger support graph dragging for phase and depth. Shift gives finer control. Enhancer compares input and output peaks. Trance Gate follows supplied host position and offers editable shapes. Convolve has eight extra synthetic responses in More IR.

## New effects

**Distortion** has 13 original transfer modes. Use the arrows or menu. Drag the response dot for frequency and Q, blend filter shapes and select pre or post processing. Drag the orange curve vertically for drive. In either X-Shaper mode, select Edit A or B and draw in the graph, then press Done. Drive morphs between the curves. Symmetric mode mirrors the positive half. The asymmetric mode uses all 33 points. Downsample uses sample hold. MIDI key tracking takes middle C as its reference. The nonlinear modes can alias at high drive.

**Flux / Space** combines a 0–7 voice modulated delay and four short, slowly amplitude-modulated widening taps. Zero voices leaves Space available. Route MIDI notes to reset Flux modulation with Retrig enabled. Space adds opposite-polarity side information, which cancels when summed to mono. Check mono playback.

**Utility** offers separate polarity switches, LP and HP filtering, low-frequency side reduction, width, balance, blend and trim. At the outer cutoff endpoints the respective filter switches out. Mono Bass rolls off the side component below its cutoff.

**Parametric EQ** applies seven stereo bands, then independent seven-band mid and side processing. The tabs select which bank to edit. Drag a node, use the wheel for Q and right-click for type, bypass, solo or reset. Double-click a node to reset. Solo auditions a band-pass around that node. The graph shows the selected bank. The analyser switches between input and output and shows combined channel energy on Stereo, the sum on Mid or the difference on Side. Slope selects the number of cascaded sections. The displayed dB-per-octave values apply to low/high cuts.

**Multiband** is the new default three-band compressor. Drag the three level rows for trim. The six shared controls apply to all bands. The matched crossover rotates phase, including at zero internal mix. Bypass returns the original dry signal.

**Multiband Advanced** uses four complementary bands plus two floating dynamic bells. Drag the crossover lines or floating dots. Set signed Range for each band. Above and Below choose which side of the threshold triggers gain changes. Master controls scale the individual settings. The gain display is indicative. The crossover uses one or two low-pass sections and a complementary residual, so the residual slopes differ from textbook symmetric crossovers. Listen monitors a detector. External requires the optional stereo sidechain bus. Without a routed key it receives silence. MIDI and sidechain routing need host verification.

These are independent designs. Matching Serum 2, Waves C6 or FL EQ 2 exactly has not been demonstrated. Parameter laws, editing gestures, artwork and audio differ. No vendor assets are bundled. The large fixed automation list preserves IDs across reorder operations. Expect many unused parameters in host lists.

## Demo and testing

The separate 36-second stereo MP3 uses NewDemo.cpp. Six seconds each of dry, Distortion, Flux / Space, Utility, EQ and externally keyed Multiband. Each section is independently peak-normalised. These are standalone DSP renders. The illustrated layout is a design preview with example curves.

Run sh test.sh with a C++17 compiler for the portable test programs. TestResults.txt records the Linux run. Before using in sessions, build on Windows, run the editor check, scan in FL Studio, test sidechain and MIDI routing, automate and reorder duplicate instances, and reopen a saved project. Start with output headroom.

## Filter
Drag across the graph for frequency and vertically for resonance. Choose Clean, Warm or Acid. Motion at zero leaves cutoff manual. Turn it either side of centre for positive or negative sweeps. Choose Envelope for input dynamics or LFO for free or tempo-relative motion. Sync follows tempo without locking phase to the transport. Level trims the result. Try Filter before Convolve to let previous tails ring, or after Convolve to sweep the whole tail. See Filter-Research.md.

## Chorus
Tri starts selected. Classic uses two gently saturated voices, Tri three, Silk two shallow voices, Lush eight and Infinity sixteen. Free rate is Hz. Choose a division below Rate to follow host tempo (fallback 120 BPM, 4/4). Depth, Tone, Width and Mix use percentages. Delay is milliseconds. Level is dB. Right-click Low Cut to show or hide its frequency slider. It keeps a first-order low band dry. The centre display shows voice motion. Watch output peaks when stacking voices.
The panel uses original procedural graphics. No third-party skin assets.
Test.cpp runs independently with a C++17 compiler. DSP tests passed on Linux. Windows compilation, visual inspection in a host, automation and listening tests remain pending.

## Convolve
The ten browser entries are original generated stereo impulses, paired A and B for Hall, Piano, Cab, Metallic and Wood. Changing the response preserves your controls. Hall A starts at 28% wet. Add just Convolve to hear it alone. The separate WAVs are 48 kHz, 24-bit PCM. MakeIR.py regenerates them with NumPy and SciPy.

Drop a WAV or AIFF on the strip or use Load. One external file is embedded with host state, replacing the previous User IR slot. Limit 10 seconds and 64 MB. Mono responses apply to both channels. Stereo uses independent L/R convolution. Four-channel responses use LL, LR, RL, RR order. The response display shows the shaped envelope. Size resamples, Tone tilts, MIN reconstructs minimum phase, Attack fades in, Decay and Damp shorten tails. Choose a division instead of ms for tempo sync. IR Gain affects wet only. Level trims the result. Monitor peaks, especially with imported files.

Each Convolve adds 128 samples of latency and each Filter adds 31. Distortion adds 32 samples at High and 48 at Ultra. The rack reports the sum. IR edits rebuild in the background and crossfade. Allow them to settle before export. Rapid automation may skip intermediate shapes. Long responses at high rates may be CPU intensive. The design approximates the reference workflow. No Xfer audio or exact sound match is claimed.

## Validation
Compile RackTests.cpp, FilterTests.cpp, Test.cpp, Check.cpp and Verify.cpp separately with a C++17 compiler and optimisation. Run Verify with the ten IR/*.wav paths as arguments. The standalone tests cover chorus, FIR reconstruction, basic shaping and the generated files. See AUDIT.md for current test results. A manual GitHub Actions workflow is included for a repository with these files at its root.

Convolve audition MP3 uses offline convolution with the same IR files, wet gain matching and peak scaling for comparison. Six seconds per example, dry then Hall A/B, Piano A/B, Cab A/B, Metallic A/B and Wood A/B.

## Quality

The header selects Draft (1x), High (2x, default), Ultra (4x) or Legacy for the entire rack. Lock keeps the selection when browsing saved chains. DAW project recall restores both the quality and lock. Older chains without quality metadata open in Legacy unless locked. Stop playback before switching so the host can update delay compensation.

Only Distortion waveshaping runs at the increased rate. Its filters, controls, deliberate sample hold and other modules retain host timing. Linear-phase half-band filters suppress images and folded harmonics, with some roll-off near Nyquist. Dry, bypass and rack mixing account for the added delay. Offline bounce follows the selected quality. Legacy preserves the earlier midpoint shaper. Draft may alias more than Legacy. No vendor DSP equivalence is claimed.

The earlier AUDIT.md describes the pre-quality build. See evidence/quality for subsequent tests. The eight-tone comparison uses coherent 48 kHz sines, peak 0.5, drive 75%, fully wet. It excludes DC and in-band harmonic bins. This proxy can miss aliases coinciding with harmonics. Ultra had the lowest median unwanted power in all four tested modes. Individual spurs can be higher than High. Wavefolding remains particularly demanding.

## Rack controls

Click a heading or its chevron to fold or reopen a section. Audio continues while folded. The compact strip retains bypass, gain, stereo levels and clip indicators. Drag a heading to the blue insertion line to reorder. The footer offers 75%, 100%, 125%, 150% and 200% zoom. Window height remains adjustable. Project state remembers zoom, window height and folded modules. Fold all and Expand all change the view without changing audio. Chain files leave workspace preferences alone. Folded states follow module identities, so newly loaded modules open expanded.

For standard attached sliders, hold Shift while dragging for velocity-sensitive adjustment, double-click the control to restore its default, or edit a displayed value. Custom graphs have their own gestures.

## Compare, undo and presets

Start on A. Click B to make a second version, then edit either side independently. Copy replaces the opposite side and asks before overwriting an existing comparison. DAW state includes both sides. A saved chain contains only the active side. Switching layouts or impulses can reset tails and temporarily pass dry audio. Compare with playback stopped if host latency changes.

Undo and Redo work separately on each side, including rack edits, parameter changes and preset loads. History is local to this instance and resets on project recall. Each direction retains up to 40 snapshots with a 64 MB soft budget and at least the latest entry. A drag is grouped. Rapid changes or automation can be grouped together. File writes and interface preferences are outside audio history. Use Ctrl+Z and Ctrl+Shift+Z if the host passes these keys through.

Each Presets menu saves or loads a .ssfx file and copies or pastes between matching modules in this rack. Saved presets appear under Documents/SpaceStack/Modules when saved in the suggested effect folder. Imported convolution impulses travel with their preset.

Auto Gain starts off. Enable it on a module and play a representative passage for several seconds. It approximates level matching using smoothed stereo RMS, with a shared correction limited to +/-12 dB. Its reference accounts for reported latency. The output gain remains a manual trim. Check peaks and listen, especially on gates, long tails and strongly coloured sounds. It is neither a loudness standard measurement nor a limiter.

## Sound refinement

High and Ultra now average the distortion transfer over each internal sample interval using four-point quadrature. The decimation phase offsets the extra internal sample of history, so reported latency remains 32 or 48 samples respectively. This can soften extreme high frequencies and changes the render of existing High and Ultra sessions. Legacy and Draft retain their previous distortion paths. Intentional sample hold is unchanged.

Delay, Flanger and Flux / Space now use four-point interpolation where sufficient history exists. Integer taps remain exact. Fractional taps retain more treble, which can also change feedback tails in existing projects. Reverb retains its existing interpolation. Keep earlier renders for comparison.

See evidence/sound for the regression results. The sweep uses the same source and analysis as evidence/quality. Timing rows 1 through 5 are the earlier build, followed by the revised build on shared Linux hardware. The extra processing costs CPU. These are synthetic checks and do not establish subjective quality or Windows performance.

Hall and Plate now account for time spent in the diffusion delays when setting decay. Small spaces can decay faster than earlier renders. Damping still shortens high-frequency tails. See evidence/reverb for band measurements and limitations.

### Reverb and convolution refinement

Below Size 45, Plate uses slightly longer internal paths and more movement when modulation is enabled. This reduces the strongest measured narrow peaks at very small settings. Hall and Plate ease the increase in side gain above Width 110. The maximum setting produces less extreme stereo separation while preserving the mono sum for the same underlying response. The default Size and Width are unaffected.

Convolve starts at the saved wet mix, gain, width and pre-delay from its first audio block. Subsequent changes remain smoothed. Imported and bundled impulses are converted to the host rate with coefficient weighting that preserves their summed gain, including taps at the boundaries. Sessions using a different rate from the impulse may need trim adjustments. FFT coefficients are prepared outside the audio callback. Latency remains 128 samples.

## Reliability pass

The audio controls and layout are unchanged. Flux now crossfades voice changes and MIDI phase resets over 12 ms. An edit during that transition also bridges the first millisecond. Previously automated changes may sound smoother. Ordinary steady settings retain their signal path.

The master RMS display now uses a 300 ms exponential power average. Peak decay is calculated sample by sample and a new playback preparation clears stale readings. Invalid external detector samples are treated as silence. Importing an unreadable or unsupported impulse preserves the last working file. Chain loading rejects ambiguous slot identities and malformed quality metadata.

The A/B comparison buffer now swaps ownership safely for equal-length snapshots. Long convolution tails distribute older partition products across the incoming block. Latency is unchanged. The accumulation order can cause small numerical differences.

Run the standalone suite with sh test.sh, then the JUCE integration executable from the project root. Its additional 50 checks are in ReviewCheck.inc. For a separate host stress render, pass the compiled VST3 bundle path and --soak to SpaceStackBinaryCheck. This measures processing calls offline. Verify actual playback in the target DAW.
