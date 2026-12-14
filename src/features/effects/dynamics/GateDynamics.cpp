#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
bool GateHold::update(bool aboveOpening, bool belowClosing, unsigned holdSamples) noexcept
{
    if (aboveOpening)
        open = true;
    if (!open || !belowClosing)
        quietSamples = 0;
    else if (quietSamples >= holdSamples)
        open = false;
    else
        ++quietSamples;
    return open;
}

float GateGain::process(float target, float attack, float release) noexcept
{
    if (!initialized)
    {
        gain.value = target;
        initialized = true;
    }
    return gain.process(target, target > gain.value ? attack : release);
}

Stereo GateDetector::process(Stereo key, float averaging, float peakRelease, float highPass, float lowPass,
                             bool rms) noexcept
{
    Stereo result {};
    for (std::size_t i = 0; i < channels.size(); ++i)
    {
        auto& state = channels[i];
        const auto high = key[i] - state.highPass.process(key[i], highPass);
        const auto sample = state.lowPass.process(high, lowPass);
        const auto magnitude = std::abs(sample);
        state.peak = keepNormal(std::max(magnitude, peakRelease * state.peak));
        const auto meanSquare = state.power.process(sample * sample, averaging);
        result[i] = rms ? std::sqrt(meanSquare) : state.peak;
    }
    return result;
}

void NoiseFloor::process(float levelDb, bool learn, bool freeze, bool quiet, float adaptiveRate, float learnRate) noexcept
{
    // Ignore digital silence so disconnecting the guitar does not erase a noise estimate.
    if (freeze || levelDb < -108.0f)
        return;
    if (learn)
    {
        floor += learnRate * (std::clamp(levelDb, -105.0f, -24.0f) - floor);
        learned = floor;
    }
    else if (quiet && levelDb < floor + 5.0f)
    {
        const auto target = std::clamp(static_cast<double>(levelDb), -105.0, std::min(-24.0, learned + 6.0));
        floor += adaptiveRate * (target - floor);
    }
}
} // namespace cyfrin
