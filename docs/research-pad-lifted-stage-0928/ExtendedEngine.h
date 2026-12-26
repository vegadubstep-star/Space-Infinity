#pragma once
// Standalone test shim. Not a JUCE substitute in the plugin.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace infinity {
constexpr double pi=3.14159265358979323846264338327950288;
struct Wavetable {static constexpr int points=512,maxFrames=64;int count=1;std::array<std::array<float,points>,maxFrames> frames{};};
}
