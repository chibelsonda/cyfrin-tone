#include "features/effects/dynamics/Expander.h"

namespace cyfrin
{
void Expander::prepare(double sampleRate) noexcept
{
    *this = Expander {};
    rate = sampleRate;
    detector.prepare(rate);
    detector.configure(0.2f, 8.0f);
    for (auto* control : { &threshold, &ratio, &attack, &release, &range })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void Expander::configure(const Values& values, bool immediate) noexcept
{
    update(threshold, param(values, Param::expanderThreshold), immediate);
    update(ratio, param(values, Param::expanderRatio), immediate);
    update(attack, timeCoefficient(param(values, Param::expanderAttack), rate), immediate);
    update(release, timeCoefficient(param(values, Param::expanderRelease), rate), immediate);
    update(range, param(values, Param::expanderRange), immediate);
}

Stereo Expander::process(Stereo input) noexcept
{
    const auto levelDb = 20.0f * std::log10(std::max(detector.process(input), 1.0e-9f));
    const auto belowThreshold = threshold.next() - levelDb;
    constexpr float halfKneeDb = 3.0f;
    const auto reductionDb = std::min(range.next(), (ratio.next() - 1.0f) * softKneeOverage(belowThreshold, halfKneeDb));
    const auto opening = attack.next();
    const auto closing = release.next();
    const auto gain = dbToGain(-reduction.process(reductionDb, reductionDb < reduction.value ? opening : closing));
    return { input[0] * gain, input[1] * gain };
}
} // namespace cyfrin
