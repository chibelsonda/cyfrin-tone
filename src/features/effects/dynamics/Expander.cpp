#include "features/effects/dynamics/Expander.h"
#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
void Expander::prepare(double sampleRate) noexcept
{
    *this = Expander {};
    rate = sampleRate;
    detector.prepare(rate);
    detector.configure(0.2f, 8.0f);
    for (auto* control : { &threshold, &ratio, &attack, &release, &range, &knee })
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
    update(knee, param(values, Param::expanderKnee), immediate);
}

Stereo Expander::process(Stereo input) noexcept
{
    const auto levelDb = 20.0f * std::log10(std::max(detector.process(input), 1.0e-9f));
    const auto belowThreshold = threshold.next() - levelDb;
    const auto reductionDb = expansionReduction(belowThreshold, ratio.next(), knee.next(), range.next());
    const auto opening = attack.next();
    const auto closing = release.next();
    const auto gain = dbToGain(-reduction.process(reductionDb, reductionDb < reduction.value ? opening : closing));
    return { input[0] * gain, input[1] * gain };
}
} // namespace cyfrin
