#include "core/Engine.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
static_assert(std::atomic<float>::is_always_lock_free);

float sanitized(float sample) noexcept
{
    return std::isfinite(sample) ? std::clamp(sample, -32.0f, 32.0f) : 0.0f;
}
float protect(float sample) noexcept
{
    constexpr float knee = 0.80f;
    constexpr float ceiling = 0.98f;
    const auto excess = std::max(0.0f, std::abs(sample) - knee);
    return std::abs(sample) <= knee ? sample : std::copysign(knee + excess / (1 + excess / (ceiling - knee)), sample);
}
Stereo blend(Stereo first, Stereo second, float amount) noexcept
{
    return { std::lerp(first[0], second[0], amount), std::lerp(first[1], second[1], amount) };
}
} // namespace

std::unique_ptr<Cabinet> Engine::prepareCabinet(double rate, std::span<const float> impulse)
{
    auto result = std::make_unique<Cabinet>();
    if (impulse.empty())
    {
        const auto factory = cabinetImpulse(rate);
        result->prepare(rate, factory);
    }
    else
        result->prepare(rate, impulse);
    return result;
}

void Engine::publishCabinet(std::unique_ptr<Cabinet> replacement) noexcept
{
    cabinet.publish(std::move(replacement));
}

void Engine::publishModel(std::unique_ptr<NamModel> replacement) noexcept
{
    model.publish(std::move(replacement));
}

void Engine::prepare(double rate, std::span<const float> impulse, std::unique_ptr<NamModel> capture)
{
    prepared = false;
    sampleRate = std::isfinite(rate) && rate >= 22050 && rate <= 192000 ? rate : 48000;
    cabinet.reset(prepareCabinet(sampleRate, impulse));
    model.reset(capture != nullptr ? std::move(capture) : std::make_unique<NamModel>());
    cabinetFade = modelFade = 0;
    dryAlignment = {};
    cabAlignment = {};
    driveAlignment = {};
    ampAlignment = {};
    dynamics.prepare(sampleRate);
    drive.prepare(sampleRate, false);
    amp.prepare(sampleRate, true);
    equalizer.prepare(sampleRate);
    delay.prepare(sampleRate);
    hall.prepare(sampleRate);
    started.fill(false);
    for (auto* control : { &inputGain, &outputGain, &wet, &protection })
        control->coefficient = timeCoefficient(7, sampleRate);
    for (auto& smoother : enabled)
        smoother.coefficient = timeCoefficient(8, sampleRate);
    for (auto& value : meterValues)
        value.store(0, std::memory_order_relaxed);
    activeOrder = serialOrder;
    orderFade = 0;
    initial = true;
    prepared = true;
}

void Engine::setTargets(const Values& values, double bpm, bool hostBypass, bool immediate) noexcept
{
    const auto set = [immediate](Smoother& smoother, float value)
    {
        smoother.target = value;
        if (immediate)
            smoother.setImmediate(value);
    };
    set(inputGain, dbToGain(values[index(Param::input)]));
    set(outputGain, dbToGain(values[index(Param::output)]));
    set(wet, hostBypass || values[index(Param::bypass)] > 0.5f ? 0.0f : values[index(Param::mix)] * 0.01f);
    set(protection, values[index(Param::protection)]);
    for (std::size_t i = 0; i < enabled.size(); ++i)
    {
        set(enabled[i], values[index(effectSwitches[i])]);
        started[i] = started[i] || enabled[i].target > 0.0f;
    }

    dynamics.configure(values);
    drive.configure(values, immediate);
    amp.configure(values, immediate);
    cabinet.current().configure(values, immediate);
    model.current().configure(values, sampleRate, immediate);
    equalizer.configure(values, immediate);
    delay.configure(values, bpm, immediate);
    hall.configure(values, immediate);
}

Stereo Engine::processEffect(Effect effect, Stereo input) noexcept
{
    const auto stage = static_cast<std::size_t>(effect);
    auto dry = input;
    switch (effect)
    {
        case Effect::drive: dry = driveAlignment.tick(input); break;
        case Effect::amp: dry = ampAlignment.tick(input); break;
        case Effect::cabinet: dry = cabAlignment.tick(input); break;
        default: break;
    }
    if (!started[stage])
        return dry;

    auto processed = input;
    switch (effect)
    {
        case Effect::gate: processed = dynamics.gate(input); break;
        case Effect::compressor: processed = dynamics.compress(input); break;
        case Effect::drive: processed = drive.process(input); break;
        case Effect::amp: processed = processAmplifier(input); break;
        case Effect::cabinet: processed = processCabinet(input); break;
        case Effect::equalizer: processed = equalizer.process(input); break;
        case Effect::delay: processed = delay.process(input); break;
        case Effect::reverb: processed = hall.process(input); break;
        case Effect::count: break;
    }
    return blend(dry, processed, enabled[stage].next());
}

Stereo Engine::processAmplifier(Stereo input) noexcept
{
    const auto analog = amp.process(input);
    auto& current = model.current();
    auto output = current.loaded() ? current.process(input) : analog;
    if (auto* replacement = model.replacement())
    {
        const auto incoming = replacement->loaded() ? replacement->process(input) : analog;
        if (modelFade >= Nonlinear::latency)
            output = blend(output, incoming, static_cast<float>(modelFade - Nonlinear::latency)
                          / static_cast<float>(assetFadeLength - Nonlinear::latency));
        if (++modelFade > assetFadeLength)
            model.finish();
    }
    return output;
}

Stereo Engine::processCabinet(Stereo input) noexcept
{
    auto output = cabinet.current().process(input);
    if (auto* replacement = cabinet.replacement())
    {
        const auto incoming = replacement->process(input);
        constexpr auto warmup = Convolver::partitionSize;
        if (cabinetFade >= warmup)
            output = blend(output, incoming, static_cast<float>(cabinetFade - warmup)
                          / static_cast<float>(assetFadeLength - warmup));
        if (++cabinetFade > assetFadeLength)
            cabinet.finish();
    }
    return output;
}

void Engine::process(float* left, float* right, std::size_t frames, const Values& unbounded,
                     Order requestedOrder, double bpm, bool hostBypass) noexcept
{
    if (!prepared || left == nullptr || frames == 0)
        return;
    if (!isValid(requestedOrder))
        requestedOrder = serialOrder;
    const auto values = bounded(unbounded);
    const auto tempo = std::isfinite(bpm) ? std::clamp(bpm, 30.0, 320.0) : 120.0;
    setTargets(values, tempo, hostBypass, initial);

    const auto newCabinet = cabinet.begin();
    if (newCabinet)
    {
        cabinetFade = 0;
        started[static_cast<std::size_t>(Effect::cabinet)] = true;
    }
    if (auto* replacement = cabinet.replacement())
        replacement->configure(values, newCabinet);
    const auto newModel = model.begin();
    if (newModel)
    {
        modelFade = 0;
        started[static_cast<std::size_t>(Effect::amp)] = true;
    }
    if (auto* replacement = model.replacement())
        replacement->configure(values, sampleRate, newModel);

    if (initial)
        activeOrder = requestedOrder;
    else if (requestedOrder != activeOrder && orderFade == 0)
        orderFade = orderFadeLength * 2;
    initial = false;

    float inputPeak = 0, outputPeak = 0;
    double inputSquare = 0, outputSquare = 0;
    for (std::size_t i = 0; i < frames; ++i)
    {
        const Stereo raw { sanitized(left[i]), sanitized(right != nullptr ? right[i] : left[i]) };
        const auto dry = dryAlignment.tick(raw);
        const auto gain = inputGain.next();
        Stereo signal { raw[0] * gain, raw[1] * gain };
        inputPeak = std::max({ inputPeak, std::abs(signal[0]), std::abs(signal[1]) });
        inputSquare += static_cast<double>(signal[0]) * signal[0] + static_cast<double>(signal[1]) * signal[1];

        auto transition = 1.0f;
        if (orderFade > 0)
        {
            if (orderFade == orderFadeLength)
                activeOrder = requestedOrder;
            transition = static_cast<float>(std::abs(orderFade - orderFadeLength)) / orderFadeLength;
            --orderFade;
        }
        for (auto effect : activeOrder)
            signal = processEffect(effect, signal);

        const auto gainOut = outputGain.next();
        const auto protectionAmount = protection.next();
        for (auto& sample : signal)
        {
            sample = sanitized(sample * gainOut);
            sample = std::lerp(sample, protect(sample), protectionAmount);
        }
        const auto output = blend(dry, signal, transition * wet.next());
        left[i] = output[0];
        if (right != nullptr)
            right[i] = output[1];
        outputPeak = std::max({ outputPeak, std::abs(output[0]), std::abs(output[1]) });
        outputSquare += static_cast<double>(output[0]) * output[0] + static_cast<double>(output[1]) * output[1];
    }
    const auto divisor = static_cast<double>(frames) * 2.0;
    const std::array reading { inputPeak, static_cast<float>(std::sqrt(inputSquare / divisor)),
                              outputPeak, static_cast<float>(std::sqrt(outputSquare / divisor)) };
    for (std::size_t i = 0; i < reading.size(); ++i)
        meterValues[i].store(reading[i], std::memory_order_relaxed);
}

MeterReading Engine::meters() const noexcept
{
    return { meterValues[0].load(std::memory_order_relaxed), meterValues[1].load(std::memory_order_relaxed),
             meterValues[2].load(std::memory_order_relaxed), meterValues[3].load(std::memory_order_relaxed) };
}
} // namespace cyfrin
