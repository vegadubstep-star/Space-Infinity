# Stereo master output and filter display

The existing master gain slider now has separate labelled L/R meters beside it, in the same header position on Main, FX and Gate. The slider track is wider and its visible label is MASTER; its existing OUTPUT accessible name and gain parameter are preserved.

The meters display -60 to 0 dBFS, with cyan segments, amber near full scale, independent short peak holds, and red clipping indicators latched until clicked. Clicking either the meter or the existing peak readout resets the appropriate peak/clip memories. The existing aggregate readout continues reporting pre-protection headroom and LIMIT activity; the L/R bars specifically report final output.

Channel peaks are accumulated in the existing scope-writing loop after downsampling, the FX rack/master gain and output protection. Two relaxed atomic peak accumulators retain transients between GUI updates. No sample values, DSP settings, host parameter definitions or preset data change. Accumulators reset during prepareToPlay.

The main filter response component now matches the envelope graph component dimensions (287 x 79 on the design canvas). Input Drive sits beside the response, with Cutoff/Resonance below, then Character/Env Depth/Saturation. Filter envelope and amp/LFO panels retain their shared proportions.

## Validation

- Linux Release smoke target rebuilt successfully.
- --studio-workflow-tests passed: independent L/R ballistics, peak release/hold, clipping latch/reset, per-channel peak comparison against every final output sample for sample audition/core/SpaceStack paths, oversized 259-sample blocks with a prepared block size of 128, drain semantics and prepare reset. Existing workflow/control-response/refinement checks also passed.
- The same test verified the new meter sits beside the master slider and remains visible/fixed across Main/FX/Gate, and that the filter response dimensions match the envelope graph.
- --ui-only passed: Main/FX/Gate bounds/snapshots at 800, 1000, 1180, 1280 and 1500 widths, sampler views, logo checks, plus a real played-note capture with both L/R meters required to be active.
- git diff --check passed.

Main-Playing.png is an actual 1280 x 868 native component snapshot while processing a held C3 note, not an illustrative mock-up. Windows/FL Studio host verification remains pending. No installer or distributable was packaged/published; the user's build hold remains active.
