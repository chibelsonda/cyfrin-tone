#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>
#include <optional>
#include <utility>

namespace cyfrin
{
/// UI label and duration expressed in quarter-note beats.
struct DelayDivision
{
    const char* name;
    float beats;
};

inline constexpr std::array delayDivisions {
    DelayDivision { "Quarter", 1.0f }, DelayDivision { "Eighth", 0.5f },
    DelayDivision { "Dotted eighth", 0.75f }, DelayDivision { "Eighth triplet", 1.0f / 3.0f }
};

/// Crosswind's additional beat length, stored separately to preserve division automation.
inline constexpr DelayDivision pingPongDottedQuarterDivision { "Dotted quarter", 1.5f };

/// Identifies a delay's time in milliseconds, sync switch, and rhythmic division in the rig snapshot.
struct DelayTiming
{
    Param time, sync, division;
};

inline constexpr DelayTiming stereoEchoTiming { Param::delayTime, Param::delaySync, Param::delayDivision };
inline constexpr DelayTiming bucketBrigadeTiming { Param::bbdTime, Param::bbdSync, Param::bbdDivision };
inline constexpr DelayTiming tapeEchoTiming { Param::tapeTime, Param::tapeSync, Param::tapeDivision };
inline constexpr DelayTiming pingPongTiming { Param::pingPongTime, Param::pingPongSync, Param::pingPongDivision };
inline constexpr DelayTiming reverseDelayTiming { Param::reverseTime, Param::reverseSync, Param::reverseDivision };
inline constexpr DelayTiming multiTapTiming { Param::multiTapTime, Param::multiTapSync, Param::multiTapDivision };
inline constexpr DelayTiming duckingTiming { Param::duckingTime, Param::duckingSync, Param::duckingDivision };
inline constexpr DelayTiming modulatedDelayTiming { Param::modDelayTime, Param::modDelaySync, Param::modDelayDivision };
inline constexpr DelayTiming shimmerDelayTiming { Param::shimmerTime, Param::shimmerSync, Param::shimmerDivision };
inline constexpr DelayTiming digitalDelayTiming { Param::digitalDelayTime, Param::digitalDelaySync, Param::digitalDelayDivision };

inline constexpr std::array delayTimings {
    std::pair { Effect::delay, stereoEchoTiming }, std::pair { Effect::bucketBrigade, bucketBrigadeTiming },
    std::pair { Effect::tapeEcho, tapeEchoTiming }, std::pair { Effect::pingPong, pingPongTiming },
    std::pair { Effect::reverseDelay, reverseDelayTiming }, std::pair { Effect::multiTap, multiTapTiming },
    std::pair { Effect::duckingDelay, duckingTiming }, std::pair { Effect::modulatedDelay, modulatedDelayTiming },
    std::pair { Effect::shimmerDelay, shimmerDelayTiming }, std::pair { Effect::digitalDelay, digitalDelayTiming }
};

/// Return the parameter mapping for tempo-capable delays, or no value for other effects.
constexpr std::optional<DelayTiming> delayTimingFor(Effect effect) noexcept
{
    for (const auto& [device, timing] : delayTimings)
        if (device == effect)
            return timing;
    return std::nullopt;
}

/// Identify parameters whose numeric values select a tempo division.
constexpr bool isDelayDivision(Param id) noexcept
{
    return std::ranges::any_of(delayTimings, [id](const auto& entry) { return entry.second.division == id; });
}

/**
 * @brief Resolve the delay time in milliseconds at the current tempo.
 * Crosswind's dotted-quarter control overrides its original division when synchronized.
 * @param values Snapshot with a division index in range when sync is enabled.
 * @param timing Parameter IDs for the effect.
 * @param bpm Positive finite tempo in beats per minute.
 */
inline float delayMilliseconds(const Values& values, DelayTiming timing, double bpm) noexcept
{
    if (param(values, timing.sync) <= 0.5f)
        return param(values, timing.time);
    if (timing.division == Param::pingPongDivision && param(values, Param::pingPongDottedQuarter) >= 0.5f)
        return static_cast<float>(60000.0 / bpm) * pingPongDottedQuarterDivision.beats;
    const auto division = static_cast<std::size_t>(std::lround(param(values, timing.division)));
    return static_cast<float>(60000.0 / bpm) * delayDivisions[division].beats;
}
} // namespace cyfrin
