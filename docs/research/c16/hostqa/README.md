# Native VST3 hosted QA draft (not compiled or executed)
Source intended for separate executable on Windows-2022/macOS-15 using
project's pinned JUCE 8.0.7. Exact bundle path must be resolved from native
build products, assert one VST3 descriptor, record source commit + binary
SHA256, architecture and host version. Do not use a mock linked processor.
VST3 host creation APIs checked in JUCE documentation
(https://docs.juce.com/master/classjuce_1_1AudioPluginFormatManager.html and
https://docs.juce.com/develop/classjuce_1_1AudioPluginFormat.html);
direct tagged 8.0.7 raw documentation was unavailable, so actual
compiler/API verification is still required. No pluginval or DAW test has
been performed by this draft.

This would add 30 *paced* real VST3-hosted stress cases across 3 host rates,
4 buffer sizes, dry 16+16 saw and table, 8-note overlapping long release,
host detune automation, native editor peer visible with message pump,
and 2-instance sequential host load. Inspect exact normalized host parameter
readback and display ("16", chosen waveform) plus separate wrapper state
roundtrip; independent processor instrumentation remains necessary for
actual live tap and released-note counts. Factory bank/project tests remain.
No audio-device, FL Studio, Ableton, Logic or subjective audition is
represented. Record process and scheduled misses separately, percentile
callback duration and start lateness, actual slack, finite output and peak.
Pacing does not skip callbacks to hide overruns. If system scheduler
lateness dominates, report it and use the controlled headless callback
matrix and repeated native ABBA as additional evidence, not pretend
host timing passed. Do not run variant while candidate 15 jobs active.
Before using: compile; inspect wrapper names (case-insensitive exact match,
reject missing/ambiguous); validate that preset 0 resets embedded FX rack
and state readback actual component/controller; verify preallocated host event buffers and separate
host/processor timing; separately test pluginval and genuine DAW.
Never weaken earlier release gates to incorporate this draft.
