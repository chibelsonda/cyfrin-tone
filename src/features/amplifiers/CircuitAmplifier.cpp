#include "features/amplifiers/CircuitAmplifier.h"

namespace cyfrin
{
namespace
{
/// Add one stereo contribution to a running weighted average while keeping a solo voice at unity.
void mixVoice(Stereo& output, float& total, Stereo voice, float weight) noexcept
{
    if (total == 0.0f)
        output = voice;
    else
        for (std::size_t channel = 0; channel < output.size(); ++channel)
            output[channel] = std::lerp(output[channel], voice[channel], weight / (total + weight));
    total += weight;
}
} // namespace

void CircuitAmplifier::prepare(double rate) noexcept
{
    for (std::size_t i = 0; i < banks.size(); ++i)
    {
        const auto mode = static_cast<OversamplingMode>(i);
        banks[i].prepare(rate, mode);
        setSpeed(modeWeights[i], 8.0f, rate);
        modeWeights[i].setImmediate(mode == OversamplingMode::standard ? 1.0f : 0.0f);
    }
}

void CircuitAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto desiredMode = static_cast<std::size_t>(oversamplingModeFor(param(values, Param::ampOversampling)));
    const auto desiredModel = index(ampModelFor(param(values, Param::ampModel)));
    for (std::size_t i = 0; i < banks.size(); ++i)
    {
        auto& weight = modeWeights[i];
        const auto dormant = weight.current == 0.0f && weight.target == 0.0f;
        const auto selected = i == desiredMode;
        update(weight, selected ? 1.0f : 0.0f, immediate);
        if (!selected && weight.current == 0.0f)
            continue;
        auto& bank = banks[i];
        // A simultaneous model and ratio change leaves the outgoing model in its own fading bank.
        if (selected)
            bank.selectedModel = desiredModel;
        bank.configure(values, immediate || dormant, dormant);
    }
}

Stereo CircuitAmplifier::process(Stereo input) noexcept
{
    Stereo output {};
    float total = 0.0f;
    for (std::size_t i = 0; i < banks.size(); ++i)
    {
        auto& envelope = modeWeights[i];
        const auto weight = envelope.current == envelope.target ? envelope.current : envelope.next();
        if (weight > 0.0f)
            mixVoice(output, total, banks[i].process(input), weight);
    }
    return output;
}

void CircuitAmplifier::Bank::prepare(double rate, OversamplingMode mode) noexcept
{
    selectedModel = index(AmpModel::vesper);
    forEachCircuit([&](auto& circuit, std::size_t i)
    {
        circuit.prepare(rate, mode);
        setSpeed(weights[i], 14.0f, rate);
        weights[i].setImmediate(i == selectedModel ? 1.0f : 0.0f);
    });
}

void CircuitAmplifier::Bank::configure(const Values& values, bool immediate, bool resetHistory) noexcept
{
    forEachCircuit([&](auto& circuit, std::size_t i)
    {
        auto& weight = weights[i];
        const auto dormant = weight.current == 0.0f && weight.target == 0.0f;
        const auto selected = i == selectedModel;
        update(weight, selected ? 1.0f : 0.0f, immediate);
        if (!selected && weight.current == 0.0f)
            return;
        if (dormant || resetHistory)
            circuit.reset();
        circuit.configure(values, immediate || dormant);
    });
}

Stereo CircuitAmplifier::Bank::process(Stereo input) noexcept
{
    Stereo output {};
    float total = 0.0f;
    forEachCircuit([&](auto& circuit, std::size_t i)
    {
        auto& envelope = weights[i];
        const auto weight = envelope.current == envelope.target ? envelope.current : envelope.next();
        if (weight > 0.0f)
            mixVoice(output, total, circuit.process(input), weight);
    });
    return output;
}
} // namespace cyfrin
