#include "features/effects/reverb/StereoRoomReflections.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cyfrin
{
namespace
{
constexpr float millisecondsPerMetre = 1000.0f / 343.0f;
constexpr float maximumSize = 1.5f;

float distance(const StereoRoomReflections::Point& from, const StereoRoomReflections::Point& to) noexcept
{
    return std::hypot(to[0] - from[0], to[1] - from[1], to[2] - from[2]);
}
}

void StereoRoomReflections::prepare(double sampleRate, const Geometry& geometry, std::size_t pathsPerPair)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    pathCount = std::clamp(pathsPerPair, std::size_t { 1 }, ReflectionPath {}.size());
    const auto& [dimensions, wallReflection, sources, microphones] = geometry;
    auto direct = std::numeric_limits<float>::max();
    for (const auto& microphone : microphones)
        for (const auto& source : sources)
            direct = std::min(direct, distance(source, microphone));

    // Rows are microphones and columns are sources.
    for (std::size_t mic = 0; mic < microphones.size(); ++mic)
        for (std::size_t source = 0; source < sources.size(); ++source)
        {
            auto& candidates = reflections[mic][source];
            std::size_t count = 0;
            for (int x = -2; x <= 2; ++x)
                for (int y = -2; y <= 2; ++y)
                    for (int z = -2; z <= 2; ++z)
                    {
                        const auto bounces = std::abs(x) + std::abs(y) + std::abs(z);
                        if (bounces == 0 || bounces > 2)
                            continue;
                        const std::array cells { x, y, z };
                        Point image;
                        float gain = 0.30f;
                        for (std::size_t axis = 0; axis < image.size(); ++axis)
                        {
                            const auto position = sources[source][axis];
                            const auto offset = cells[axis] % 2 == 0 ? position : dimensions[axis] - position;
                            image[axis] = static_cast<float>(cells[axis]) * dimensions[axis] + offset;
                            gain *= std::pow(wallReflection[axis], static_cast<float>(std::abs(cells[axis])));
                        }
                        const auto path = distance(image, microphones[mic]);
                        candidates[count++] = { (path - direct) * millisecondsPerMetre, gain / path };
                    }
            const auto earlier = [](const Reflection& a, const Reflection& b) { return a.milliseconds < b.milliseconds; };
            std::partial_sort(candidates.begin(), candidates.begin() + pathCount, candidates.end(), earlier);
        }

    for (std::size_t source = 0; source < reflectionLines.size(); ++source)
    {
        const auto longest = std::max(reflections[0][source][pathCount - 1].milliseconds,
                                      reflections[1][source][pathCount - 1].milliseconds);
        reflectionLines[source].prepare(static_cast<std::size_t>(longest * maximumSize * samplesPerMillisecond) + 4);
    }
}

void StereoRoomReflections::reset() noexcept
{
    for (auto& line : reflectionLines)
        line.reset();
}

Stereo StereoRoomReflections::process(Stereo input, float scale) noexcept
{
    Stereo wet {};
    const auto samples = scale * samplesPerMillisecond;
    for (std::size_t mic = 0; mic < wet.size(); ++mic)
        for (std::size_t source = 0; source < input.size(); ++source)
            for (std::size_t path = 0; path < pathCount; ++path)
            {
                const auto& ray = reflections[mic][source][path];
                wet[mic] += ray.gain * reflectionLines[source].read(ray.milliseconds * samples);
            }
    for (std::size_t source = 0; source < input.size(); ++source)
        reflectionLines[source].push(input[source]);
    return wet;
}
} // namespace cyfrin
