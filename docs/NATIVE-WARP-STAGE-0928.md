# Measure clean warp F's remaining worst-case host-rate costs
The completed [F result](NATIVE-WARP-PARTIAL-F-RESULT-0928.md) proves
exact same research-PCM local-field dependencies, but 96k full overlap
every no-MIDI callback missed. Mean ~4.5ms vs 2.66667 deadline. Neither
the prior narrow F improvement nor the independent full4x dependency
(~2.4%) reaches the release gate. Before another speculative SIMD
change, measure actual source and note costs with the clean warp
algorithm and dependencies selected on both host rates.

Explicit [qa-warp-stage] Windows-only CI injection; no production DSP
or parameter change, same verified F experiment. Five original cases
44 moving,46 held including Signature drift,47 local mix,48 local
mix/res/noise/widths,49 unsupported sustain fallback. 48k128 and96k256,
each six mirrored passes modes1/3/4/4/3/1; 2250 callbacks per case/pass,
11250/pass, total135000. All full16×2 and full24 including16 released,
zero tracked allocation/delete. Same binary clocked mode PCM hash must
match for each rate/case (60 records, retain one actual WAV per rate/case);
not a 4x sound-equivalence test. Failed diagnostics retained.

Mode1 outer host/render setup/sample loop/after. Mode3 from prior
profile rotates sample 1/16, measures note entry/local LFO/control,
envelope/cutoff, mix/amp, source pitch/scan/modulator, nested source
stack, filter, VCA and remainder. New clean mirror/PWM full16/scalar
sampled route counts. Mode4 adds nested clean source shape setup,
four-lane phase, lookup and gain/mix clocks, classifies each group by
all four support extents <=.5 vs other/overlapping support; no events
omitted. Mode4 extra instrumentation costs are part of outer timings;
all medians nonadditive, sampled clocks are not exact callback CPU.
Assert 2111 full24/16 no-MIDI callbacks per case/pass; mode3/4 expected
sampled full16 calls for each oscillator 192/384 per such callback,
scalar0, four groups per stack mode4, same nested clock counts.
Raw wall, raw cycle, p50/p95/p99/p99.9/max/slack, matched active/tail/MIDI
groups, raw sampled counts and worst callbacks. Not release timing,
no claim that raw cycles are thread CPU or that scheduler explains misses.

Local exact injection anchors checked against F draft, Python syntax,
workflow YAML and separately compiled actual instrumented WarpProbe
GCC C++17 AVX2. 100000 randomized full16 comparisons mode1 vs4 all
phase/mid/side exact;204693 disjoint and195307 other groups, exact
count proofs. Native MSVC/JUCE compile and outcome pending. Ordinary
full workflow remains unchanged; do not repeat full CTest or factory
audit solely for added clocks, but run all original gates on any
meaningful integrated candidate before release.

Related separate original mathematical source work:
[FM streaming ring and sampled motion](research-fm-ring-0928/NOTES.md),
[fixed-weight cohort deposition](research-fm-cohort-0928/NOTES.md).
Full source-only synthetic 24x2x16 still misses worst case budgets;
no automatic adoption. FM/nonlinear/warp motion quality and architecture
remain unresolved. Production remains full4x, no release ZIP. 

## Corrected native diagnostic
First real run compiled successfully but stopped after 11250 mode1
callbacks because the checker missed the established 64-host-sample
chunking. [Verified failure evidence and correction](NATIVE-WARP-STAGE-FAILURE-0928.md).
Independent actual call-site chunk, render-entry frame and sampled-frame
counts now qualify every callback before nested route checks. Same workload,
unchanged DSP, no reduction of any gate. Second native result pending.
