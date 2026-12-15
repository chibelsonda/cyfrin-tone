#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/// Early stereo reflection processor built from a bounded set of room image paths.
class StereoRoomReflections
{
public:
    using Point = std::array<float, 3>;
    /// Dimensions and positions used to generate normalized early reflection taps.
    struct Geometry
    {
        Point dimensions;
        Point wallReflection;
        std::array<Point, 2> sources, microphones;
    };

    /// Derive the room reflection paths and allocate history for the given rate in Hz and path count per channel pair.
    void prepare(double sampleRate, const Geometry& geometry, std::size_t pathsPerPair);
    /// Discard early reflection history while retaining paths and allocated storage.
    void reset() noexcept;
    /// Render one stereo frame with the room size applied as a relative path-length scale.
    Stereo process(Stereo input, float scale) noexcept;

private:
    struct Reflection
    {
        float milliseconds = 0.0f, gain = 0.0f;
    };

    // A rectangular room has six first-order and eighteen second-order images.
    using ReflectionPath = std::array<Reflection, 24>;
    std::array<std::array<ReflectionPath, 2>, 2> reflections;
    std::array<DelayLine, 2> reflectionLines;
    std::size_t pathCount = 0;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
