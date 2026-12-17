# Infinity Signature Sound — 2026-12-17

Base: CPU stage 3 commit 385ee531881c3ea2b4b083fffec687388fdbb987. All earlier CPU optimisations are retained. The production synth stays at 4x internal oversampling; no extra oscillators, convolution, tables or effects.

## Usage
Open MAIN > LAB > SIGNATURE. ORIGINAL is 0%, BALANCED is 65%, FULL is 100%. The continuous Signature Sound parameter is appended to the host parameter layout, so prior parameter indices remain stable. Balanced and Full select Analogue mode. New Init patches use Balanced. Old project/preset states explicitly migrate to 0% (including when a different Signature patch was playing before recall); factory presets retain their authored voicing until the user enables Signature and saves. Digital mode and imported sample voices bypass the new DSP. Controls smooth over 30 ms. The envelope preview includes the new neutral contour defaults.

## DSP implementation
- Two independent per-oscillator M/S tone circuits, sharing rate coefficients: 175/650 Hz complementary low-mid body, 6.2 kHz gentle high-frequency rounding, a stronger low-frequency side reduction before pan. The mono sum is not used as a source of additional stereo energy. An additional headroom allowance is bounded to 0.54 dB for coherent stacks, zero at a single tap.
- Separate zero-origin pre-filter and post-VCA asymmetric rational color, with DC compensation applied to the correction only. Fixed modest calibration rather than AGC, no change to user velocity/amp controls. Post shape uses the existing nominal 0.14 voice-voltage calibration. Correction input is bounded for extreme resonant values.
- Small sub-cent per-oscillator drift layered on the existing deterministic variation. At Full its contribution is bounded to 1.05 cents and uses a linearized pitch multiplier, not an additional exponential.
- A small resonant low-pass bass support shelf on the actual filtered output (no filter bypass leakage), restricted to original low-pass modes 0, 1, 4, 5, rolling off the compensation at very low cutoff. The ladder solver and bass-retention settings stay unchanged.
- Neutral capacitor-style amp/filter curves become modestly more expressive, retaining total stage timing, exact endpoint, user-defined contour and legacy envelope family. Cache shared curve targets and rate coefficients. SSE2 two-channel tone and color operations with scalar fallback; no new nonlinear oversampling stage (the existing engine already operates at 4x).
- Zero amount returns unmodified original samples. Previously saved states have an explicit 0% migration. Individual tests confirm bypass, not a complete VST sample-by-sample regression.

## Executed tests
`g++ -std=c++17 -O3 native-vst3/Tests/SignatureVoicingCore.cpp -o signature-core && ./signature-core`

GCC standalone SSE2 and scalar (compiled with `-U__SSE2__`) builds both passed. Checks include 100,000 zero-path comparisons, 200,000 randomized automation samples, stereo mono-sum preservation, bounded drift, authored-contour preservation, exact ADSR endpoints and timing, DC, harmonics, resonant LP support, and RMS-matched dry saw probes at 1/7/16 taps.
At 65%:
- At 192 kHz internal rate, 60 Hz side gain -2.78 dB versus 4.2 kHz -0.22 dB. Similar at 48 and 96 kHz.
- 200 Hz sine through the two color stages: RMS change -0.067 dB, H2 -39.83 dBc, H3 -39.92 dBc. These are subtle harmonics, not a loudness trick.
- Resonant LP 110 Hz support +0.43 dB; excluded filter modes unchanged.
- Dry simulated saw voice RMS changes +0.27 / +0.16 / -0.09 dB at 1 / 7 / 16 taps; peak changes -0.18 / -0.20 / -0.35 dB. After RMS matching, signal difference around -29.5 to -29.8 dB relative to dry RMS, confirming a small voicing change rather than volume only.
- One representative isolated SSE2 probe (96,000 internal samples, median of 3): 1 tap 9.97 -> 13.55 ms; 7 taps 12.33 -> 15.95 ms; 16 taps 16.93 -> 20.04 ms. Added work ~3.1–3.6 ms per 96,000 samples on this hardware; relative time +18–36% in the simplified probe. Shared-system timing varies. This is a real active-voice cost, not a whole-plugin CPU measurement. It is why the path is opt-in for existing patches and why the production factor has not been raised.

## Remaining integration validation
The environment has GCC but not a complete JUCE/CMake/Windows toolchain. No Windows binary built, and no claim of host-tested or subjectively superior audio. The simplified probe is not the complete plugin. Register both the dependency-free core and the full JUCE host check (`SpaceInfinitySmoke --signature-sound-tests`), which verifies old/new project recall, renders a dry A/B, and checks Digital bypass independence. Run this together with the existing smoke suite in a Windows Release build. The CPU benchmark adds dry lead, chord and pad Original/Signature pairs at 64/128/256/512 sample buffers. Compare p95/p99 and deadline misses, and conduct level-matched listening tests with saws, pulse, high notes, acid, pads, stabs, filter sweeps, mono and chords. Prioritize preserving CPU headroom and patch recall before release.
