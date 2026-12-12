#include "features/effects/dynamics/OpticalCompressor.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
void OpticalCompressor::prepare(double rate) noexcept
{
    *this = OpticalCompressor {};
    sampleRate = rate;
    detectorAttack = timeCoefficient(0.6f, rate);
    detectorRelease = timeCoefficient(18.0f, rate);
    fastRelease = timeCoefficient(65.0f, rate);
    slowAttack = timeCoefficient(340.0f, rate);
    slowRelease = timeCoefficient(1150.0f, rate);
    for (auto* control : { &threshold, &attack, &mix, &makeup })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void OpticalCompressor::configure(const Values& values, bool immediate) noexcept
{
    update(threshold, param(values, Param::optoThreshold), immediate);
    update(attack, timeCoefficient(param(values, Param::optoAttack), sampleRate), immediate);
    update(mix, 0.01f * param(values, Param::optoMix), immediate);
    update(makeup, dbToGain(param(values, Param::optoMakeup)), immediate);
}

Stereo OpticalCompressor::process(Stereo samples) noexcept
{
    const auto peak = std::max(std::abs(samples[0]), std::abs(samples[1]));
    const auto envelope = detector.process(peak, peak > detector.value ? detectorAttack : detectorRelease);
    const auto aboveThreshold = 20.0f * std::log10(std::max(envelope, 1.0e-9f)) - threshold.next();
    const auto demand = std::min(30.0f, 0.75f * softKneeOverage(aboveThreshold, 6.0f));

    const auto fastAttack = attack.next();
    const auto fast = fastCell.process(demand, demand > fastCell.value ? fastAttack : fastRelease);
    // The slow cell charges during sustained reduction and extends the recovery.
    const auto slow = slowCell.process(demand, demand > slowCell.value ? slowAttack : slowRelease);
    reductionDb = std::lerp(fast, slow, 0.36f);

    const auto gain = std::lerp(1.0f, dbToGain(-reductionDb), mix.next()) * makeup.next();
    return { samples[0] * gain, samples[1] * gain };
}
} // namespace cyfrin
