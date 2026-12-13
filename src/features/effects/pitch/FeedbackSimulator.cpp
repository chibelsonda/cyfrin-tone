#include "features/effects/pitch/FeedbackSimulator.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr float minimumLevel = 0.0012f;
constexpr float maximumWetPeak = 0.30f;
constexpr float pitchJumpRatio = 0.045f;
}

void FeedbackSimulator::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    lockFrames = static_cast<unsigned>(0.025 * rate);
    muteFrames = static_cast<unsigned>(0.018 * rate);
    fallStep = static_cast<float>(1.0 / (0.11 * rate));
    referenceRetention = 1.0f - timeCoefficient(1500.0f, rate);
    setSpeed(level, 12.0f, rate);
    configure(defaults(), true);
    reset();
}

void FeedbackSimulator::reset() noexcept
{
    voices = {};
    for (auto& voice : voices)
    {
        voice.tracker.prepare(rate);
        setSpeed(voice.increment, 12.0f, rate);
    }
}

void FeedbackSimulator::configure(const Values& values, bool immediate) noexcept
{
    harmonic = 1.0f + std::round(param(values, Param::feedbackHarmonic));
    riseStep = static_cast<float>(1000.0 / (param(values, Param::feedbackRise) * rate));
    update(level, param(values, Param::feedbackLevel) * 0.01f, immediate);
}

Stereo FeedbackSimulator::process(Stereo input, float enabled) noexcept
{
    const auto amount = level.next() * enabled;
    for (std::size_t i = 0; i < voices.size(); ++i)
    {
        auto& voice = voices[i];
        const auto [pitch, inputLevel] = voice.tracker.process(input[i]);
        const auto floor = std::max(minimumLevel, voice.reference * 0.025f);
        voice.quietFrames = std::abs(input[i]) < floor ? std::min(voice.quietFrames + 1, muteFrames) : 0;
        const auto audible = inputLevel >= floor && voice.quietFrames < muteFrames;

        // Let small bends move the tracked note. A pitch jump must settle again before feedback builds.
        if (audible && pitch > 0.0f)
        {
            const auto nearby = std::abs(pitch - voice.pitch) <= voice.pitch * pitchJumpRatio;
            voice.stableFrames = nearby ? std::min(voice.stableFrames + 1, lockFrames) : 0;
            voice.pitch = pitch;
        }
        else
        {
            voice.stableFrames = 0;
            voice.pitch = 0.0f;
        }

        const auto locked = voice.stableFrames == lockFrames;
        if (locked)
            update(voice.increment, static_cast<float>(voice.pitch * harmonic / rate), voice.bloom == 0.0f);
        voice.phase += voice.increment.next();
        if (voice.phase >= 1.0)
            voice.phase -= 1.0;

        // Keep some of the initial note's energy as the string decays, with a fixed ceiling on the added voice.
        const auto trackedLevel = audible ? std::min(inputLevel, maximumWetPeak) : 0.0f;
        voice.reference = std::max(trackedLevel, keepNormal(voice.reference * referenceRetention));
        voice.bloom = locked ? std::min(1.0f, voice.bloom + riseStep) : std::max(0.0f, voice.bloom - fallStep);
        const auto wet = amount * voice.reference * voice.bloom * voice.bloom;
        if (wet > 0.0f)
            input[i] += wet * static_cast<float>(std::sin(2.0 * std::numbers::pi * voice.phase));
    }
    return input;
}
} // namespace cyfrin
