#include "features/cabinets/CabinetModel.h"

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace cyfrin
{
namespace
{
float tailGain(std::size_t framesRemaining, double rate) noexcept
{
    return static_cast<float>(std::min(1.0, (static_cast<double>(framesRemaining) / rate) * 250.0));
}

std::vector<float> foundryImpulse(double sampleRate)
{
    if (!std::isfinite(sampleRate) || sampleRate < 8000 || sampleRate > 192000)
        sampleRate = 48000;
    const auto size = static_cast<std::size_t>(sampleRate * 0.027);
    std::vector<float> impulse(size);
    float cone = 0.0f, air = 0.0f, dc = 0.0f;
    const auto alpha = [sampleRate](double hz)
    {
        return static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * hz / sampleRate));
    };
    const auto coneAlpha = alpha(4700);
    const auto airAlpha = alpha(3150);
    const auto dcAlpha = alpha(60);
    constexpr std::array<double, 5> reflectionTime { 0.00048, 0.00091, 0.00166, 0.00285, 0.00455 };
    constexpr std::array<float, 5> reflectionLevel { 0.30f, -0.25f, 0.20f, -0.11f, 0.065f };
    for (std::size_t i = 0; i < size; ++i)
    {
        const auto time = static_cast<double>(i) / sampleRate;
        auto source = i == 0 ? 0.84f : 0.0f;
        for (std::size_t reflection = 0; reflection < reflectionTime.size(); ++reflection)
            if (i == static_cast<std::size_t>(std::round(reflectionTime[reflection] * sampleRate)))
                source += reflectionLevel[reflection];
        source += static_cast<float>((0.010 * std::sin(2 * std::numbers::pi * 118 * time) * std::exp(-330 * time)
                                    + 0.013 * std::sin(2 * std::numbers::pi * 920 * time) * std::exp(-560 * time))
                                     * 48000 / sampleRate);
        cone += coneAlpha * (source - cone);
        air += airAlpha * (cone - air);
        dc += dcAlpha * (air - dc);
        impulse[i] = (air - dc) * tailGain(size - i, sampleRate);
    }
    return impulse;
}
void addArrival(std::span<float> impulse, double seconds, double rate, float gain)
{
    const auto arrival = seconds * rate;
    const auto frame = static_cast<std::size_t>(arrival);
    const auto fraction = static_cast<float>(arrival - static_cast<double>(frame));
    impulse[frame] += gain * (1.0f - fraction);
    impulse[frame + 1] += gain * fraction;
}

std::vector<float> bedrockImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.045));
    // Eight drivers in two columns, summed at one fixed virtual microphone.
    std::array<double, 8> distances {};
    std::size_t driver = 0;
    double totalWeight = 0;
    for (const auto x : { -0.145, 0.145 })
        for (const auto z : { -0.4335, -0.1445, 0.1445, 0.4335 })
        {
            const auto distance = std::hypot(x + 0.086, z - 0.142, 0.46);
            distances[driver++] = distance;
            totalWeight += 1.0 / (distance * distance);
        }
    const auto closest = *std::ranges::min_element(distances);
    for (const auto distance : distances)
    {
        const auto delay = (distance - closest) / 343.0;
        const auto weight = static_cast<float>(0.92 / (totalWeight * distance * distance));
        addArrival(impulse, delay, rate, weight);
        addArrival(impulse, delay + 0.00132, rate, 0.11f * weight);
        addArrival(impulse, delay + 0.00261, rate, -0.065f * weight);
    }

    const auto sealed = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, 38.0)), 1.23f);
    StateVariableFilter<float> enclosure;
    OnePole cone, air;
    const auto coneCorner = lowpassCoefficient(4050.0f, rate);
    const auto airCorner = lowpassCoefficient(5150.0f, rate);
    for (std::size_t i = 0; i < impulse.size(); ++i)
    {
        const auto response = enclosure.process(impulse[i], sealed);
        const auto radiated = impulse[i] - response.low - sealed.k * response.band;
        impulse[i] = air.process(cone.process(radiated, coneCorner), airCorner) * tailGain(impulse.size() - i, rate);
    }
    return impulse;
}

struct OpenBackCutoffs
{
    float cabinetEdge, cone, air, coupling;
};

void filterOpenBack(std::span<float> front, std::span<const float> rear, double rate, OpenBackCutoffs cutoffs)
{
    OnePole cabinetEdge, cone, air, coupling;
    const auto edgeCorner = lowpassCoefficient(cutoffs.cabinetEdge, rate);
    const auto coneCorner = lowpassCoefficient(cutoffs.cone, rate);
    const auto airCorner = lowpassCoefficient(cutoffs.air, rate);
    const auto couplingCorner = lowpassCoefficient(cutoffs.coupling, rate);
    for (std::size_t i = 0; i < front.size(); ++i)
    {
        const auto radiated = front[i] + cabinetEdge.process(rear[i], edgeCorner);
        const auto filtered = air.process(cone.process(radiated, coneCorner), airCorner);
        front[i] = (filtered - coupling.process(filtered, couplingCorner)) * tailGain(front.size() - i, rate);
    }
}

std::vector<float> brambleImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.036));
    impulse.front() = 0.83f;
    addArrival(impulse, 0.00026, rate, 0.052f);
    addArrival(impulse, 0.00170, rate, 0.15f);

    // The rear of the cone radiates with opposite polarity. The baffle delays and
    // attenuates that path before it reaches the same virtual microphone.
    std::vector<float> rear(impulse.size());
    addArrival(rear, 0.00075, rate, -0.34f);
    addArrival(rear, 0.00310, rate, -0.14f);
    filterOpenBack(impulse, rear, rate, { 1900.0f, 6400.0f, 4800.0f, 66.0f });
    return impulse;
}

std::vector<float> anvilImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.030));
    std::vector<float> farDriver(impulse.size());

    // Two driver centers 33 cm apart with a fixed microphone 35 cm from the baffle
    // and 10 cm toward the first driver. Align the nearer arrival to sample zero.
    const auto nearDistance = std::hypot(0.165 - 0.100, 0.35);
    const auto farDistance = std::hypot(0.165 + 0.100, 0.35);
    const auto farDelay = (farDistance - nearDistance) / 343.0;
    impulse.front() = 0.73f;
    addArrival(farDriver, farDelay, rate, static_cast<float>(0.34 * nearDistance / farDistance));
    addArrival(impulse, 0.00088, rate, -0.09f);
    addArrival(impulse, 0.00156, rate, 0.11f);

    const auto sealed = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, 92.0)), 1.12f);
    StateVariableFilter<float> enclosure;
    OnePole nearCone, farCone, air;
    const auto nearCorner = lowpassCoefficient(5750.0f, rate);
    const auto farCorner = lowpassCoefficient(3500.0f, rate);
    const auto airCorner = lowpassCoefficient(5000.0f, rate);
    for (std::size_t i = 0; i < impulse.size(); ++i)
    {
        const auto sum = nearCone.process(impulse[i], nearCorner) + farCone.process(farDriver[i], farCorner);
        const auto response = enclosure.process(sum, sealed);
        const auto radiated = sum - response.low - sealed.k * response.band;
        impulse[i] = air.process(radiated, airCorner) * tailGain(impulse.size() - i, rate);
    }
    return impulse;
}

std::vector<float> windrowImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.034));

    // The drivers are 28 cm apart. The fixed microphone is 39 cm from the baffle
    // and 2.9 cm above the midpoint, so the two front arrivals are nearly aligned.
    const auto upperDistance = std::hypot(0.140 - 0.029, 0.39);
    const auto lowerDistance = std::hypot(0.140 + 0.029, 0.39);
    const auto lowerDelay = (lowerDistance - upperDistance) / 343.0;
    impulse.front() = 0.53f;
    addArrival(impulse, lowerDelay, rate, 0.44f);
    addArrival(impulse, 0.00028, rate, 0.065f);
    addArrival(impulse, 0.00166, rate, -0.08f);

    std::vector<float> rear(impulse.size());
    addArrival(rear, 0.00063, rate, -0.35f);
    addArrival(rear, lowerDelay + 0.00118, rate, -0.22f);
    addArrival(rear, 0.00285, rate, -0.07f);
    filterOpenBack(impulse, rear, rate, { 2400.0f, 6900.0f, 5600.0f, 92.0f });
    return impulse;
}

std::vector<float> kindlingImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.024));
    impulse.front() = 0.84f;
    addArrival(impulse, 0.00019, rate, 0.10f);
    addArrival(impulse, 0.00061, rate, -0.083f);

    // A small sealed enclosure limits bass, while the baffle reinforces the midrange.
    const auto sealed = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, 155.0)), 1.28f);
    const auto baffle = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, 1080.0)), 0.95f);
    StateVariableFilter<float> enclosure, baffleResonance;
    OnePole cone, air;
    const auto coneCorner = lowpassCoefficient(3500.0f, rate);
    const auto airCorner = lowpassCoefficient(4020.0f, rate);
    for (std::size_t i = 0; i < impulse.size(); ++i)
    {
        const auto response = enclosure.process(impulse[i], sealed);
        const auto radiated = impulse[i] - response.low - sealed.k * response.band;
        const auto resonant = radiated + 0.45f * baffleResonance.process(radiated, baffle).band;
        impulse[i] = air.process(cone.process(resonant, coneCorner), airCorner) * tailGain(impulse.size() - i, rate);
    }
    return impulse;
}

std::vector<float> larkImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.028));
    impulse.front() = 0.81f;
    addArrival(impulse, 0.00014, rate, 0.09f);
    addArrival(impulse, 0.00122, rate, 0.06f);

    // The partially covered rear attenuates the opposite-polarity paths.
    std::vector<float> rear(impulse.size());
    addArrival(rear, 0.00056, rate, -0.255f);
    addArrival(rear, 0.00197, rate, -0.105f);
    filterOpenBack(impulse, rear, rate, { 1700.0f, 5300.0f, 4650.0f, 87.0f });
    return impulse;
}
} // namespace

std::vector<float> cabinetImpulse(double sampleRate, CabinetModel model)
{
    if (!std::isfinite(sampleRate) || sampleRate < 8000 || sampleRate > 192000)
        sampleRate = 48000;
    switch (model)
    {
        case CabinetModel::bedrock: return bedrockImpulse(sampleRate);
        case CabinetModel::bramble: return brambleImpulse(sampleRate);
        case CabinetModel::anvil: return anvilImpulse(sampleRate);
        case CabinetModel::windrow: return windrowImpulse(sampleRate);
        case CabinetModel::kindling: return kindlingImpulse(sampleRate);
        case CabinetModel::lark: return larkImpulse(sampleRate);
        case CabinetModel::foundry: return foundryImpulse(sampleRate);
    }
    return foundryImpulse(sampleRate);
}
} // namespace cyfrin
