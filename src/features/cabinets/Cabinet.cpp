#include "features/cabinets/Cabinet.h"

#include <cmath>
#include <type_traits>

namespace cyfrin
{
namespace
{
float alignedSample(DelayLine& history, float input, const DelayTapCrossfade& timing, float direction) noexcept
{
    history.push(input);
    return timing.read([&history, input, direction](float offset)
    {
        const auto delay = offset * direction;
        if (delay <= 0.0f)
            return input;
        // The newest sample sits one position behind the write head.
        if (delay < 1.0f)
            return std::lerp(input, history.readSample(2), delay);
        return history.readCubic(delay + 1.0f);
    });
}
} // namespace

void Cabinet::prepareConvolution(Convolution& convolution, std::span<const float> impulse, CabinetConvolution mode)
{
    const auto limit = cabinetConvolutionInfo(mode).impulseSamples;
    if (mode == CabinetConvolution::lowLatency)
        convolution.emplace<LowLatencyConvolver>().prepare(impulse, limit);
    else
        convolution.emplace<Convolver>().prepare(impulse, limit);
}

template<class PreparedConvolution>
float Cabinet::convolve(PreparedConvolution& convolution, float input) noexcept
{
    return std::visit([input](auto& processor) { return processor.process(input); }, convolution);
}

void Cabinet::RoomReturn::prepare(double rate, std::span<const float> impulse, CabinetConvolution mode)
{
    const auto limit = cabinetConvolutionInfo(mode).impulseSamples;
    auto& first = convolvers.front();
    if (mode == CabinetConvolution::lowLatency)
        first.emplace<LowLatency>().prepare(impulse, limit);
    else
        first.emplace<Standard>().prepare(impulse, limit);
    std::visit([this](const auto& prepared)
    {
        convolvers.back().emplace<std::remove_cvref_t<decltype(prepared)>>(prepared);
    }, first);
    setSpeed(gain, 15.0f, rate);
}

void Cabinet::RoomReturn::reset() noexcept
{
    std::visit([](auto& processor) { processor.reset(); }, convolvers.front());
    std::visit([](auto& processor) { processor.reset(processor.partitionSize / 2); }, convolvers.back());
}

void Cabinet::prepare(double sampleRate, std::span<const float> impulse, std::span<const float> blendImpulse,
                      CabinetConvolution mode, std::span<const float> roomImpulse)
{
    rate = sampleRate;
    low = {};
    high = {};
    setSpeed(lowCoefficient, 10, rate);
    setSpeed(highCoefficient, 10, rate);
    setSpeed(micBlend, 15, rate);
    setSpeed(micPolarity, 5, rate);
    micPolarity.setImmediate(1.0f);
    setSpeed(outputGain, 10, rate);
    outputGain.setImmediate(1.0f);
    setSpeed(outputPan, 10, rate);
    outputPan.setImmediate(0.0f);
    for (auto& convolver : convolvers)
        prepareConvolution(convolver, impulse, mode);
    pair.reset();
    if (!blendImpulse.empty())
    {
        auto& microphones = pair.emplace();
        const auto samplesPerMillisecond = static_cast<float>(rate * 0.001);
        const auto maximum = parameters[index(Param::cabMicDelay)].maximum;
        const auto capacity = static_cast<std::size_t>(std::ceil(maximum * samplesPerMillisecond)) + 4;
        microphones.timing.prepare(samplesPerMillisecond, 10.0f);
        for (std::size_t channel = 0; channel < microphones.second.size(); ++channel)
        {
            prepareConvolution(microphones.second[channel], blendImpulse, mode);
            microphones.firstHistory[channel].prepare(capacity);
            microphones.secondHistory[channel].prepare(capacity);
        }
    }
    room.reset();
    if (!roomImpulse.empty())
        room.emplace().prepare(rate, roomImpulse, mode);
}
void Cabinet::configure(const Values& values, bool immediate) noexcept
{
    update(lowCoefficient, lowpassCoefficient(param(values, Param::cabLowCut), rate), immediate);
    update(highCoefficient, lowpassCoefficient(param(values, Param::cabHighCut), rate), immediate);
    update(micBlend, param(values, Param::cabMicBlend) * 0.01f, immediate);
    update(micPolarity, param(values, Param::cabMicInvert) >= 0.5f ? -1.0f : 1.0f, immediate);
    update(outputGain, dbToGain(param(values, Param::cabLevel)), immediate);
    update(outputPan, param(values, Param::cabPan) * 0.01f, immediate);
    if (pair)
        pair->timing.setTarget(param(values, Param::cabMicDelay) * static_cast<float>(rate * 0.001), immediate);
    if (room)
    {
        const auto gain = param(values, Param::cabRoom) * 0.01f;
        if (gain > 0.0f && room->gain.current == 0.0f && room->gain.target == 0.0f)
        {
            // The zero return skips convolution. Invalidate its old history before accepting fresh input.
            room->reset();
        }
        update(room->gain, gain, immediate);
    }
}
Stereo Cabinet::process(Stereo samples, bool stereoOutput) noexcept
{
    const auto lowCut = lowCoefficient.next();
    const auto highCut = highCoefficient.next();
    const auto gain = outputGain.next();
    const auto mix = pair ? micBlend.next() : 0.0f;
    const auto polarity = pair ? micPolarity.next() : 1.0f;
    const auto roomGain = room ? room->gain.next() : 0.0f;
    if (pair)
        pair->timing.beginFrame();
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
    {
        const auto input = samples[channel];
        auto filtered = convolve(convolvers[channel], input);
        if (pair)
        {
            // Delay the first mic for negative offsets and the second for positive offsets.
            const auto first = alignedSample(pair->firstHistory[channel], filtered, pair->timing, -1.0f);
            const auto second = alignedSample(pair->secondHistory[channel], convolve(pair->second[channel], input),
                                              pair->timing, 1.0f);
            filtered = std::lerp(first, second * polarity, mix);
        }
        if (roomGain > 0.0f)
            filtered += roomGain * convolve(room->convolvers[channel], input);
        samples[channel] = high[channel].process(filtered - low[channel].process(filtered, lowCut), highCut) * gain;
    }
    if (pair)
        pair->timing.advance();
    const auto pan = outputPan.next();
    if (stereoOutput && pan != 0.0f)
    {
        const auto amount = std::abs(pan);
        const auto destination = pan < 0.0f ? 0u : 1u;
        const auto mono = 0.5f * (samples[0] + samples[1]);
        samples[destination] = std::lerp(samples[destination], mono, amount);
        samples[1u - destination] *= 1.0f - amount;
    }
    return samples;
}
} // namespace cyfrin
