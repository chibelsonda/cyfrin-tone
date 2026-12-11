#include "features/amplifiers/CircuitAmplifier.h"

namespace cyfrin
{
void CircuitAmplifier::prepare(double rate) noexcept
{
    forEachCircuit([&](auto& circuit, std::size_t i)
    {
        circuit.prepare(rate);
        setSpeed(weights[i], 14.0f, rate);
        weights[i].setImmediate(i == index(AmpModel::vesper) ? 1.0f : 0.0f);
    });
}

void CircuitAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto desired = index(ampModelFor(param(values, Param::ampModel)));
    forEachCircuit([&](auto& circuit, std::size_t i)
    {
        auto& weight = weights[i];
        const auto dormant = weight.current == 0.0f && weight.target == 0.0f;
        const auto selected = i == desired;
        update(weight, selected ? 1.0f : 0.0f, immediate);
        if (!selected && weight.current == 0.0f)
            return;
        if (dormant)
            circuit.reset();
        circuit.configure(values, immediate || dormant);
    });
}

Stereo CircuitAmplifier::process(Stereo input) noexcept
{
    Stereo output {};
    float total = 0.0f;
    forEachCircuit([&](auto& circuit, std::size_t i)
    {
        const auto weight = weights[i].next();
        if (weight <= 0.0f)
            return;
        const auto sample = circuit.process(input);
        if (total == 0.0f)
        {
            output = sample;
            total = weight;
            return;
        }
        total += weight;
        for (std::size_t channel = 0; channel < output.size(); ++channel)
            output[channel] = std::lerp(output[channel], sample[channel], weight / total);
    });
    return output;
}
} // namespace cyfrin
