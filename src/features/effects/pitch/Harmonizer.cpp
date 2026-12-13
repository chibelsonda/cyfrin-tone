#include "features/effects/pitch/Harmonizer.h"

#include "features/effects/pitch/DiatonicHarmony.h"

#include <cmath>

namespace cyfrin
{
void Harmonizer::prepare(double sampleRate)
{
    constexpr double maximumAgeStep = 0.50; // A perfect fifth up.
    voice.prepare(sampleRate, maximumAgeStep, std::min(12500.0f, static_cast<float>(sampleRate * 0.18)));
    for (auto& tracker : trackers)
        tracker.prepare(sampleRate);
    setSpeed(mix, 14.0f, sampleRate);
    setSpeed(lock, 6.0f, sampleRate);
    previousPitch = 0.0f;
    trackingChannel = 0;
    note = -1;
    shift = 0;
    configure(defaults(), true);
}

void Harmonizer::configure(const Values& values, bool immediate) noexcept
{
    const auto newKey = static_cast<int>(std::lround(param(values, Param::harmonyKey)));
    const auto newScale = static_cast<std::size_t>(std::lround(param(values, Param::harmonyScale)));
    const auto newInterval = static_cast<std::size_t>(std::lround(param(values, Param::harmonyInterval)));
    if (immediate || newKey != key || newScale != scale || newInterval != interval)
    {
        key = newKey;
        scale = newScale;
        interval = newInterval;
        updateHarmony(immediate);
    }
    update(mix, param(values, Param::harmonyMix) * 0.01f, immediate);
}

void Harmonizer::updateNote(float hertz) noexcept
{
    if (previousPitch == hertz)
        return;
    previousPitch = hertz;

    int detected = -1;
    if (hertz > 0.0f)
    {
        const auto midi = 69.0f + 12.0f * std::log2(hertz / 440.0f);
        // Keep small bends around a note boundary from toggling its harmony.
        detected = note >= 0 && std::abs(midi - static_cast<float>(note)) <= 0.60f
            ? note : static_cast<int>(std::lround(midi));
    }
    if (detected != note)
    {
        note = detected;
        updateHarmony(false);
    }
}

void Harmonizer::updateHarmony(bool immediate) noexcept
{
    const auto target = note >= 0 ? harmonySemitones(note, key, scale, interval) : std::nullopt;
    update(lock, target.has_value() ? 1.0f : 0.0f, immediate);
    if (target && (immediate || shift != *target))
    {
        shift = *target;
        voice.configure(std::exp2(shift / 12.0), immediate);
    }
}

Stereo Harmonizer::process(Stereo input) noexcept
{
    const std::array readings { trackers[0].process(input[0]), trackers[1].process(input[1]) };
    const auto other = 1 - trackingChannel;
    // Let a strong new note take over from a fading channel without switching on every peak.
    if (readings[other].hertz > 0.0f && (readings[trackingChannel].hertz == 0.0f
        || readings[other].level > 2.0f * readings[trackingChannel].level))
        trackingChannel = other;
    updateNote(readings[trackingChannel].hertz);
    const auto wet = voice.process(input);
    const auto blend = mix.next() * lock.next();
    return { std::lerp(input[0], wet[0], blend), std::lerp(input[1], wet[1], blend) };
}
} // namespace cyfrin
