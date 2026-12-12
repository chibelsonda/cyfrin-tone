#include "features/effects/drive/TransparentOverdrive.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cyfrin
{
namespace
{
constexpr double kneeWidth = 0.62;
constexpr double kneeWidthSquared = kneeWidth * kneeWidth;

double excess(double input) noexcept
{
    const auto threshold = input < 0.0 ? 0.31 : 0.24;
    return std::max(0.0, std::abs(input) - threshold);
}

// The cubic knee compresses into a constant output above the knee. Apply
// antiderivative antialiasing only to the difference from the linear path.
double correction(double input) noexcept
{
    const auto amount = excess(input);
    const auto compression = amount <= kneeWidth ? amount * amount * amount / (3.0 * kneeWidthSquared)
                                                 : kneeWidth / 3.0 + amount - kneeWidth;
    return -std::copysign(compression, input);
}

double integratedCorrection(double input) noexcept
{
    const auto amount = excess(input);
    if (amount <= kneeWidth)
    {
        const auto square = amount * amount;
        return -(square * square) / (12.0 * kneeWidthSquared);
    }
    const auto beyondKnee = amount - kneeWidth;
    return -(kneeWidthSquared / 12.0 + beyondKnee * (kneeWidth / 3.0 + 0.5 * beyondKnee));
}
} // namespace

void TransparentOverdrive::prepare(double rate) noexcept
{
    channels = {};
    dcCoefficient = lowpassCoefficient(12.0f, rate);
    lowCoefficient = lowpassCoefficient(1750.0f, rate);
    for (auto* control : { &drive, &treble, &blend, &level })
        setSpeed(*control, 12.0f, rate);
    drive.setImmediate(1.0f);
    treble.setImmediate(0.0f);
    blend.setImmediate(0.0f);
    level.setImmediate(1.0f);
}

void TransparentOverdrive::configure(const Values& values, bool immediate) noexcept
{
    update(drive, dbToGain(param(values, Param::transparentGain)), immediate);
    update(treble, dbToGain(param(values, Param::transparentTone)) - 1.0f, immediate);
    update(blend, param(values, Param::transparentBlend) * 0.01f, immediate);
    update(level, dbToGain(param(values, Param::transparentLevel)), immediate);
}

Stereo TransparentOverdrive::process(Stereo samples) noexcept
{
    const auto gain = drive.next();
    const auto correctionMix = blend.next() / gain;
    const auto shelf = treble.next();
    const auto outputGain = level.next();
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        auto& channel = channels[i];
        const auto input = static_cast<double>(samples[i]) * gain;
        const auto integral = integratedCorrection(input);
        const auto delta = input - channel.previousInput;
        const auto residue = static_cast<float>(std::abs(delta) < 1.0e-5
            ? correction(std::midpoint(input, channel.previousInput))
            : (integral - channel.previousIntegral) / delta);
        channel.previousInput = input;
        channel.previousIntegral = integral;
        const auto ac = residue - channel.dc.process(residue, dcCoefficient);
        const auto mixed = samples[i] + ac * correctionMix;
        const auto high = mixed - channel.low.process(mixed, lowCoefficient);
        samples[i] = (mixed + shelf * high) * outputGain;
    }
    return samples;
}
} // namespace cyfrin
