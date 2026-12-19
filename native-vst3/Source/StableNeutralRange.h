#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

namespace infinity {
// Retain the existing linear range and step grid, but make the specified
// neutral value (0) exact. Fused multiply-add can leave a tiny non-zero
// residual in both continuous remapping and min-anchored step snapping on
// Apple Silicon. A neutral host reset must not enable an otherwise empty rack.
// Use only for bipolar ranges whose declared default is an on-grid zero.
inline juce::NormalisableRange<float> stableNeutralRange(float low, float high,
                                                       float interval = 0.0f)
{
    juce::NormalisableRange<float> range {
        low, high,
        [](float a, float b, float t) {
            return t == -a / (b - a) ? 0.0f : a + (b - a) * t;
        },
        [](float a, float b, float value) { return (value - a) / (b - a); },
        [interval](float a, float b, float value) {
            if (interval > 0.0f) {
                const float index = std::floor((value - a) / interval + 0.5f);
                const float neutralIndex = std::floor(-a / interval + 0.5f);
                if (index == neutralIndex)
                    return 0.0f;
                value = a + interval * index;
            }
            return juce::jlimit(a, b, value);
        }
    };
    // Keep JUCE's original range metadata (including display precision).
    range.interval = interval;
    return range;
}
}
