# SPACESTACK — PIXEL-ACCURATE GUI RECONSTRUCTION

I have attached a reference image showing exactly how I want the SpaceStack interface to look.

This image is not a mood board, a loose design reference or general inspiration. It is the definitive visual specification for the interface.

I want you to reproduce its aesthetic as accurately as technically possible.

Do not introduce your own artistic interpretation. Do not simplify the graphical elements. Do not substitute generic JUCE controls. Do not create something that merely resembles the reference.

The goal is for the finished SpaceStack interface and the reference image to look virtually identical when viewed side by side, whilst retaining fully functioning controls and audio processing.

## 1. Analyse the reference image

Before writing any interface code, thoroughly analyse the attached image.

Identify and document:

- Exact layout proportions.
- Panel dimensions.
- Control positions.
- Horizontal and vertical alignment.
- Margins and internal spacing.
- Background colours.
- Gradient colours and directions.
- Material textures.
- Metallic finishes.
- Light sources.
- Highlight positions.
- Shadow depth and softness.
- Border thickness.
- Corner radii.
- Typography.
- Font weights.
- Letter spacing.
- Knob dimensions.
- Knob geometry.
- Indicator positions.
- Meter appearance.
- Graph styling.
- Button geometry.
- Visual layering.
- Overall contrast and brightness.

Sample colours directly from the reference image wherever possible instead of estimating them.

Create a proportional coordinate system based on the reference image's original dimensions.

Every major interface element should be positioned according to this coordinate system.

## 2. Exact visual fidelity

Match the reference as closely as possible in all of the following areas:

- Overall appearance.
- Panel geometry.
- Surface finishes.
- Colour palette.
- Lighting.
- Depth.
- Typography.
- Control styling.
- Graphical displays.
- Visual hierarchy.
- Spacing.
- Alignment.
- Proportions.

Do not modernise, reinterpret or redesign the supplied aesthetic.

Do not replace textured surfaces with flat colours.

Do not replace realistic rotary knobs with simple circles.

Do not replace recessed displays with generic rectangular backgrounds.

Do not remove subtle highlights and shadows because they are difficult to implement.

Every small graphical detail contributes to the premium appearance.

## 3. Graphical rendering architecture

If the project uses JUCE, create a completely bespoke graphical rendering system using custom Components, LookAndFeel classes and paint routines.

Do not rely on default JUCE visual components.

Separate the visual implementation into reusable components, including:

- Hardware-style rotary knobs.
- Metallic panels.
- Recessed displays.
- Custom buttons.
- Toggle switches.
- Preset selectors.
- LED indicators.
- Level meters.
- Effect-chain entries.
- Section headers.
- Graphical displays.
- Custom menus.
- Sliders.
- Scrollbars.

Use vector rendering for sharp geometric elements and appropriately licensed high-resolution raster textures where necessary to achieve realistic material finishes.

Cache expensive graphical assets rather than rendering complex textures and gradients continuously.

Where procedural vector rendering cannot accurately achieve the reference appearance, create bespoke graphical assets.

Prioritise visual fidelity rather than selecting the easiest implementation method.

## 4. Realistic hardware-style knobs

The rotary controls must reproduce the appearance of the reference image.

Build each knob using multiple graphical layers where appropriate:

1. Recessed mounting area.
2. Ambient contact shadow.
3. Outer metallic rim.
4. Bevelled edge.
5. Main knob surface.
6. Directional lighting gradient.
7. Subtle material texture.
8. Inner highlight.
9. Position indicator.
10. Surrounding value arc.
11. Parameter label.
12. Numerical value display.

The knob must appear to have physical depth and believable material properties.

All controls must share a consistent light source.

Do not use exaggerated bevels, excessive reflections or cheap-looking plastic effects.

The knobs must remain visually consistent throughout their entire rotation.

Where appropriate, investigate high-resolution knob sprites or filmstrip rendering with sufficient frames to provide smooth movement.

## 5. Materials, textures and lighting

Reproduce the materials visible in the reference image.

Pay particular attention to:

- Brushed metal grain.
- Anodised metallic surfaces.
- Dark graphite.
- Metallic accent colours.
- Subtle surface imperfections.
- Recessed areas.
- Soft ambient shadows.
- Fine edge highlights.
- Physical separation between panels.

Textures must be subtle and professionally integrated.

Avoid obvious repeating texture patterns, visual noise, excessive gradients and artificial-looking reflections.

The result should resemble professionally photographed studio hardware, not a basic computer-drawn interface.

## 6. Typography

Match the reference typography as closely as possible.

Identify the closest appropriately licensed font family.

Match:

- Character shapes.
- Font weights.
- Letter spacing.
- Text sizes.
- Vertical alignment.
- Horizontal alignment.
- Capitalisation.
- Numerical formatting.
- Text contrast.

Use consistent numerical spacing for changing parameter values.

Do not use generic default system typography where it differs from the reference.

## 7. Multiband compressor

Reconstruct the compressor's appearance using the same visual design system.

The main compressor interface must remain extremely easy to use, following Serum 2's functional workflow.

The primary controls should be:

- Threshold.
- Ratio.
- Attack.
- Release.
- Gain.
- Mix.
- Single-band / Multiband selector.

Provide a clean three-band graphical display when multiband mode is active.

Keep detailed crossover settings and independent band controls inside a collapsible advanced panel.

Do not clutter the main interface with unnecessary technical controls.

Maintain sophisticated multiband DSP behind this simplified interface.

All gain-reduction indicators and level displays must be connected to real audio measurements.

## 8. Apply the aesthetic to every effects module

The reference image establishes the visual identity for the entire product.

Apply the same materials, typography, knob designs, spacing, lighting and graphical styling consistently to:

- Compressor.
- Multiband compressor.
- Filter.
- Equaliser.
- Distortion.
- Chorus.
- Phaser.
- Flanger.
- Delay.
- Reverb.
- Convolver.
- Trance gate.
- Stereo utility.
- Enhancer.
- All future effects modules.

Where the reference image does not show a particular module, extend its existing visual language without introducing a different aesthetic.

Every module must look as though it was designed by the same professional graphical designer.

## 9. Preserve functionality

This is a complete graphical reconstruction, not a replacement of the audio-processing engine.

Preserve all existing:

- DSP algorithms.
- Parameters.
- Automation.
- Presets.
- State restoration.
- Dynamic module loading.
- Drag-and-drop reordering.
- Independent module instances.
- Audio-thread safety.
- Latency compensation.

Every visible control must remain connected to its corresponding DSP parameter.

Do not create a static image with non-functioning controls placed over it.

The result must be a fully interactive professional VST3 plugin.

## 10. Scaling and rendering quality

Design around the native dimensions of the reference image.

The interface must look exceptionally sharp at its original size and scale proportionally at other sizes.

Support high-DPI rendering and Windows display scaling.

Test at 100%, 125%, 150% and 200% scaling.

Ensure:

- Text remains sharp.
- Knobs remain proportionally correct.
- Textures do not become blurred.
- Panels remain aligned.
- Controls do not overlap.
- Borders remain consistent.
- No graphical elements become distorted.

Use an appropriate minimum window size to preserve usability.

## 11. Screenshot comparison and visual regression testing

This stage is mandatory.

After implementing the interface:

1. Compile the plugin.
2. Render the actual graphical interface.
3. Capture a screenshot at the reference image's native dimensions.
4. Compare the screenshot directly against the supplied reference image.
5. Identify every meaningful visual discrepancy.
6. Correct the discrepancies.
7. Rebuild and capture another screenshot.
8. Repeat the comparison.

Where available, use image-analysis tools to compare:

- Pixel colours.
- Element boundaries.
- Relative proportions.
- Control positioning.
- Brightness.
- Contrast.
- Structural similarity.
- Edge alignment.
- Colour distribution.

Create side-by-side comparisons and difference overlays.

Use these tools to identify visual discrepancies, while accounting for intentional differences such as parameter values and live meter movement.

Do not rely exclusively on an automated similarity score.

Inspect the actual rendered interface visually.

## 12. Prohibited shortcuts

Do not:

- Use generic JUCE controls.
- Approximate the entire interface using basic rectangles and circles.
- Replace realistic material textures with flat backgrounds.
- Substitute unrelated fonts.
- Change the colour scheme.
- Change the overall proportions without a functional reason.
- Remove subtle graphical details.
- Introduce excessive neon effects.
- Introduce a generic futuristic gaming aesthetic.
- Make the interface look like a web dashboard.
- Make the interface look like a development prototype.
- Sacrifice aesthetics simply to reduce implementation time.
- Claim the interface matches the reference without rendering and comparing it.

## 13. Final visual acceptance criteria

The redesigned SpaceStack interface must:

- Look virtually identical to the supplied reference in its aesthetic.
- Retain the reference's premium material quality.
- Reproduce its lighting, depth and graphical sophistication.
- Have professionally rendered hardware-style controls.
- Maintain accurate spacing and typography.
- Remain consistent across every effects module.
- Be fully interactive and functional.
- Remain sharp at high resolutions.
- Preserve audio-processing stability.
- Be suitable for commercial release.

Treat this as a high-end professional graphical reconstruction project.

Do not stop after producing an approximate first attempt.

Continue refining the actual rendered interface until meaningful visual discrepancies have been corrected.

If your environment cannot render or capture screenshots of the plugin, explicitly document that limitation. Do not claim visual verification has taken place when it has not.

The supplied reference image is the final authority for all aesthetic decisions.