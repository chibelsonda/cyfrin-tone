#include "core/dsp/MonophonicPitchTracker.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float minimumTrackingLevel = 0.0006f;
constexpr float maximumMismatch = 0.17f;
} // namespace

void MonophonicPitchTracker::prepare(double sampleRate) noexcept
{
    *this = MonophonicPitchTracker {};
    decimation = static_cast<int>(std::ceil(sampleRate / maximumTrackingRate));
    trackingRate = sampleRate / decimation;
    firstLag = static_cast<std::size_t>(trackingRate / maximumPitch);
    lastLag = static_cast<std::size_t>(std::ceil(trackingRate / minimumPitch)) + 1;
    analysisInterval = static_cast<int>(std::lround(trackingRate * 0.003));
    dcCoefficient = lowpassCoefficient(17.0f, sampleRate);
    trackingCoefficient = lowpassCoefficient(static_cast<float>(trackingRate * 0.25), sampleRate);
    differenceCoefficient = timeCoefficient(9.0f, trackingRate);
    amplitude.prepare(sampleRate);
    amplitude.configure(5.0f, 36.0f);
}

float MonophonicPitchTracker::estimatePitch() const noexcept
{
    std::array<float, historySize> mismatch {};
    float total = 0.0f;
    for (std::size_t lag = 1; lag <= lastLag; ++lag)
    {
        total += errors[lag];
        mismatch[lag] = total > 0.0f ? errors[lag] * static_cast<float>(lag) / total : 1.0f;
    }

    for (auto lag = firstLag; lag < lastLag; ++lag)
    {
        if (mismatch[lag] >= maximumMismatch || mismatch[lag] > mismatch[lag - 1] || mismatch[lag] >= mismatch[lag + 1])
            continue;
        const auto before = errors[lag - 1];
        const auto centre = errors[lag];
        const auto after = errors[lag + 1];
        const auto curvature = before + after - 2.0f * centre;
        const auto offset = curvature > 0 ? std::clamp(0.5f * (before - after) / curvature, -0.5f, 0.5f) : 0.0f;
        const auto estimate = static_cast<float>(trackingRate / (static_cast<double>(lag) + offset));
        if (estimate >= minimumPitch && estimate <= maximumPitch)
            return estimate;
    }
    return 0.0f;
}

MonophonicPitchTracker::Reading MonophonicPitchTracker::process(float input) noexcept
{
    input -= dc.process(input, dcCoefficient);
    const auto level = amplitude.process({ input, input });
    if (level < minimumTrackingLevel)
    {
        pitch = 0.0f;
        hasSignal = false;
        return { pitch, level };
    }
    if (!hasSignal)
    {
        history.fill(0);
        errors.fill(0);
        trackingLow = {};
        writePosition = 0;
        decimationPhase = analysisCountdown = 0;
        hasSignal = true;
    }
    for (auto& filter : trackingLow)
        input = filter.process(input, trackingCoefficient);
    if (++decimationPhase != decimation)
        return { pitch, level };
    decimationPhase = 0;

    // Both copies give the lag loop one contiguous span across the ring wrap.
    auto* newest = history.data() + writePosition + historySize;
    for (std::size_t lag = 1; lag <= lastLag; ++lag)
    {
        const auto difference = input - *(newest - lag);
        auto& error = errors[lag];
        error += differenceCoefficient * (difference * difference - error);
    }
    *newest = history[writePosition] = input;
    if (++writePosition == historySize)
        writePosition = 0;
    if (--analysisCountdown <= 0)
    {
        analysisCountdown = analysisInterval;
        pitch = estimatePitch();
    }
    return { pitch, level };
}
} // namespace cyfrin
