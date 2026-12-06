# Main-page panel proportions

The filter envelope previously occupied a wider panel than the amp envelope while its graph was constrained to the smaller graph size. This left broad empty margins and squeezed six envelope knobs into a different arrangement.

The modulation row now has four equal 299-pixel panels on the 1280-pixel design canvas: amp envelope, LFO 1, LFO 2 and filter envelope. All four graphs fill their panel width with matching insets and height. The amp and filter envelopes both have five aligned ADHSR controls.

The existing filter-envelope amount control is placed in the filter tone section, labelled **ENV DEPTH**. Its original `filterEnvAmount` attachment, accessible name and automation remain intact. Character, envelope depth and saturation share the second tone row. No extra parameter or duplicate control was introduced.

The lower strip groups Performance, Voice & Blend and Live Output into separate panels. Glide, balance and Melt align together; Life and A > B are stacked beside them. The output scope has a larger grid and existing peak/RMS measurements.

## Verification

- Release smoke executable rebuilt successfully on Linux.
- `--ui-only` passed Main/FX/Gate snapshots and visible-control bounds at widths 800, 1000, 1180, 1280 and 1500, plus sampler views at 800 and 1280.
- `--studio-workflow-tests` passed, including equal modulation panel/graph proportions, graph width coverage, envelope-depth placement and live parameter binding, and depth visibility across Main/FX/Gate.
- Existing control-response, refinement, modulation/compare/save and original-sample workflow checks included in that test passed.
- `git diff --check` passed.

`Main-Before.png` and `Main-After.png` are actual native component snapshots of the Init preset at the same 1280 x 760 editor size. These checks do not substitute for Windows/FL Studio host testing. No audio DSP or parameter definitions changed in this pass. The previous sound-pass validator remains scoped to its historical source revision.

No installer or downloadable build was packaged or published. CPU profiling/optimisation is still pending; this layout pass does not claim a CPU reduction.
