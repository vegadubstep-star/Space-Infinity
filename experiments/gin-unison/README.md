# Original Gin DSP reference experiment

This is an isolated console benchmark, not Space Infinity's production engine,
not a VST3, and not a distributable plugin. The current production parameter,
preset and sound engine contracts are unchanged.

## Upstream provenance

- [FigBug/Wavetable](https://github.com/FigBug/Wavetable) uses Gin's
  `WTVoicedStereoOscillator` for its two wavetable oscillators.
  Wavetable tree 841805a1e28a001f7531c777086463697ad4fd8e records exact submodules:
  - [Gin b9a3fd448201f1ba87a4bd159eeedd8a1c92ac53](https://github.com/FigBug/Gin/tree/b9a3fd448201f1ba87a4bd159eeedd8a1c92ac53)
  - [JUCE 654bdbc7a9db0dae90849b44abe91f339e9f0768](https://github.com/juce-framework/JUCE/tree/654bdbc7a9db0dae90849b44abe91f339e9f0768)
- Gin copyright Roland Rabien; BSD-3-Clause notice retained in
  `LICENSE-GIN.txt`. Gin's bundled MIPP notice (MIT) retained in
  `LICENSE-MIPP.txt`. The original Gin library is fetched unmodified; the
  only new code is the benchmark adapter and runner.
- No Wavetable UI, presets, branding or wavetable assets are imported.
- Before any binary redistribution or integration, audit the exact
  transitive components and JUCE license and reproduce all required notices.
  This experiment is not a license clearance for a commercial product.

## Experiment design

Gin's original unison layer computes tap pitch and gain in the block loop and
renders contiguous sample spans; its original SIMD/scalar code is left intact.
The reference makes 16 taps available, with the constructor used as designed.
It uses a synthetic saw (generated here), a single frame, upstream FFT table
generation, and upstream DC processing. The comparison uses the existing
Infinity AVX2 table kernel on supported Intel/AMD, otherwise the repository's
scalar table reference, with a synthetic nine-mip saw. Both generate two
oscillator stacks per note and the same nominal note/detune/spread/gain values.
The reference and comparison have different table size, interpolation, phase
advance order, DC handling and summation. This is a throughput and rough output
sanity comparison, not a PCM null or aliasing quality test. The Gin code is
intentionally unchanged; no presumed optimisations are applied to it.

1x, 2x, 4x are **internal oscillator rendering rates** representing different
workload sizes, not a full oversampling pipeline; output resampling and filters
are deliberately excluded. The probe has no note allocator, modulation matrix,
sample-accurate automation, envelopes, filters, FX, tails or audio host. Static
and block-changing detune stress cases use the same input trajectories. Allocate
all voices and buffers before timing, alternate order of engines, warm up, and
record 400 callbacks per engine/case/repeat. Report mean, p50/p95/p99/max and
deadline misses against the host block duration, plus finite non-silent output,
RMS/peak, DC, stereo correlation and mono energy. These checks cannot establish
that an isolated engine is sonically superior or glitch-free in a DAW.

## Decision gate

Do not replace production DSP merely because the reference is faster, or
because a single timing run is promising. Next: determine whether the original
block renderer can consume Infinity's continuous sample-accurate modulation
without excessive splitting; preserve its unison curves, phase and preset
semantics; evaluate whole-processor CPU and p99/p99.9 misses on native platforms
under note overlap/tails, pitch bends, FM/warp, sample-rate and buffer changes;
perform spectrum/alias/mono and loudness-matched dry listening comparisons.
Only after this is demonstrated and licensing is audited should we consider
adopting the exact source dependency behind an independently designed Infinity
voice adapter and packaging Windows/macOS.

## Run

```
cmake -S experiments/gin-unison -B build-gin-reference -DCMAKE_BUILD_TYPE=Release
cmake --build build-gin-reference --config Release --target InfinityGinProbe --parallel 3
# Run InfinityGinProbe from the CMake target artefacts with a CSV output path.
python experiments/gin-unison/report.py path/to/results.csv
```

CI compiles the pinned source on the two native platforms; it does not
package or publish the plugin. Local environment lacks JUCE/CMake, so the actual
dependency-based native compile and timing tests have not been run locally.

