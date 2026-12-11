#include "core/audio/Engine.h"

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

std::size_t stageLatency(Slot slot) noexcept
{
    switch (effectOf(slot))
    {
        case Effect::drive:
        case Effect::amp: return OversampledWaveshaper::latency;
        case Effect::cabinet: return Convolver::partitionSize;
        default: return 0;
    }
}

double supportedRate(double rate) noexcept
{
    return std::isfinite(rate) && rate >= 22050 && rate <= 192000 ? rate : 48000;
}
} // namespace

template<class Resource, std::size_t Latency>
void Engine::AssetVoice<Resource, Latency>::reset(std::unique_ptr<Resource> initial) noexcept
{
    dry = {};
    resource.reset(std::move(initial));
    fade = 0;
}

template<class Resource, std::size_t Latency>
template<class Configure>
bool Engine::AssetVoice<Resource, Latency>::begin(Configure configure) noexcept
{
    const auto changed = resource.begin();
    if (changed)
        fade = 0;
    if (auto* replacement = resource.replacement())
        configure(*replacement, changed);
    return changed;
}

template<class Resource, std::size_t Latency>
template<class Render>
Stereo Engine::AssetVoice<Resource, Latency>::process(Render render) noexcept
{
    auto output = render(resource.current());
    if (auto* replacement = resource.replacement())
    {
        const auto incoming = render(*replacement);
        if (fade >= Latency)
            output = blend(output, incoming, static_cast<float>(fade - Latency)
                          / static_cast<float>(assetFadeLength - Latency));
        if (++fade > assetFadeLength)
            resource.finish();
    }
    return output;
}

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

void Engine::publishCabinet(std::unique_ptr<Cabinet> replacement, Slot slot) noexcept
{
    if (effectOf(slot) == Effect::cabinet)
        banks[bankOf(slot)].cabinet.resource.publish(std::move(replacement));
}

void Engine::publishModel(std::unique_ptr<NamModel> replacement, Slot slot) noexcept
{
    if (effectOf(slot) == Effect::amp)
        banks[bankOf(slot)].model.resource.publish(std::move(replacement));
}

void Engine::prepare(double rate, std::span<const float> impulse, std::unique_ptr<NamModel> capture)
{
    RigAssets assets;
    if (!impulse.empty())
        assets.cabinets.front() = prepareCabinet(supportedRate(rate), impulse);
    assets.models.front() = std::move(capture);
    prepareRig(rate, std::move(assets));
}

void Engine::prepareRig(double rate, RigAssets assets)
{
    prepared = false;
    sampleRate = supportedRate(rate);
    dryAlignment = {};
    splitAlignment = {};
    for (std::size_t i = 0; i < banks.size(); ++i)
    {
        auto& bank = banks[i];
        auto& impulse = assets.cabinets[i];
        auto& capture = assets.models[i];
        bank.cabinet.reset(impulse != nullptr ? std::move(impulse) : prepareCabinet(sampleRate));
        bank.model.reset(capture != nullptr ? std::move(capture) : std::make_unique<NamModel>());
        bank.amp.prepare(sampleRate);
        bank.driveAlignment = {};
        bank.gate.prepare(sampleRate);
        bank.compressor.prepare(sampleRate);
        bank.drive.prepare(sampleRate);
        bank.equalizer.prepare(sampleRate);
        bank.chorus.prepare(sampleRate);
        bank.flanger.prepare(sampleRate);
        bank.phaser.prepare(sampleRate);
        bank.tremolo.prepare(sampleRate);
        bank.harmonicTremolo.prepare(sampleRate);
        bank.vibrato.prepare(sampleRate);
        bank.rotary.prepare(sampleRate);
        bank.vibe.prepare(sampleRate);
        bank.autoPan.prepare(sampleRate);
        bank.bucketBrigade.prepare(sampleRate);
        bank.tapeEcho.prepare(sampleRate);
        bank.pingPong.prepare(sampleRate);
        bank.delay.prepare(sampleRate);
        bank.hall.prepare(sampleRate);
    }
    started.fill(false);
    for (auto* control : { &inputGain, &outputGain, &wet, &protection, &branchBlend })
        control->coefficient = timeCoefficient(7, sampleRate);
    for (auto& smoother : enabled)
        smoother.coefficient = timeCoefficient(8, sampleRate);
    for (auto& value : meterValues)
        value.store(0, std::memory_order_relaxed);
    activeRoute = {};
    orderFade = 0;
    routeWarmup = 0;
    initial = true;
    prepared = true;
}

void Engine::setTargets(const std::array<Values, bankCount>& settings, double bpm, bool hostBypass, bool immediate) noexcept
{
    const auto& values = settings[0];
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
    set(branchBlend, values[index(Param::branchBlend)] * 0.01f);
    for (std::size_t i = 0; i < enabled.size(); ++i)
    {
        const auto slot = static_cast<Slot>(i);
        const auto effect = effectOf(slot);
        set(enabled[i], settings[bankOf(slot)][index(effectSwitches[static_cast<std::size_t>(effect)])]);
        started[i] = started[i] || enabled[i].target > 0.0f;
    }

    for (std::size_t i = 0; i < banks.size(); ++i)
    {
        auto& bank = banks[i];
        const auto& controls = settings[i];
        bank.gate.configure(controls);
        bank.compressor.configure(controls);
        bank.drive.configure(controls, immediate);
        bank.equalizer.configure(controls, immediate);
        bank.chorus.configure(controls, immediate);
        bank.flanger.configure(controls, immediate);
        bank.phaser.configure(controls, immediate);
        bank.tremolo.configure(controls, immediate);
        bank.harmonicTremolo.configure(controls, immediate);
        bank.vibrato.configure(controls, immediate);
        bank.rotary.configure(controls, immediate);
        bank.vibe.configure(controls, immediate);
        bank.autoPan.configure(controls, immediate);
        bank.bucketBrigade.configure(controls, bpm, immediate);
        bank.tapeEcho.configure(controls, bpm, immediate);
        bank.pingPong.configure(controls, bpm, immediate);
        bank.delay.configure(controls, bpm, immediate);
        bank.hall.configure(controls, immediate);
        bank.amp.configure(controls, immediate);
        const auto configureCabinet = [&controls](Cabinet& cabinet, bool reset) { cabinet.configure(controls, reset); };
        const auto configureModel = [this, &controls](NamModel& model, bool reset) { model.configure(controls, sampleRate, reset); };
        configureCabinet(bank.cabinet.resource.current(), immediate);
        configureModel(bank.model.resource.current(), immediate);
        if (bank.cabinet.begin(configureCabinet))
            started[index(i == 0 ? Slot::cabinet : Slot::cabinet2)] = true;
        if (bank.model.begin(configureModel))
            started[index(i == 0 ? Slot::amp : Slot::amp2)] = true;
    }
}

void Engine::applyRoute(const Route& route) noexcept
{
    activeRoute = route;
    const auto& split = route.split;
    if (!split.active())
        return;

    std::size_t latencyA = 0, latencyB = 0;
    for (auto i = split.before; i < split.before + split.branchA; ++i)
        latencyA += stageLatency(route.order[i]);
    for (auto i = split.before + split.branchA; i < split.join(); ++i)
        latencyB += stageLatency(route.order[i]);
    const auto longer = std::max(latencyA, latencyB);
    // Restore the latency of the former serial route after matching both branches.
    splitDelay = { longer - latencyA, longer - latencyB, std::min(latencyA, latencyB) };
}

Stereo Engine::processRange(Stereo signal, std::size_t begin, std::size_t end) noexcept
{
    for (auto i = begin; i < end; ++i)
        signal = processEffect(activeRoute.order[i], signal);
    return signal;
}

Stereo Engine::processRoute(Stereo signal) noexcept
{
    const auto amount = branchBlend.next();
    const auto& split = activeRoute.split;
    if (!split.active())
        return processRange(signal, 0, slotCount);

    const auto source = processRange(signal, 0, split.before);
    const auto middle = split.before + split.branchA;
    const auto a = splitAlignment[0].tick(processRange(source, split.before, middle), splitDelay[0]);
    const auto b = splitAlignment[1].tick(processRange(source, middle, split.join()), splitDelay[1]);
    const auto joined = splitAlignment[2].tick(blend(a, b, amount), splitDelay[2]);
    return processRange(joined, split.join(), slotCount);
}

float Engine::transitionGain(const Route& requested) noexcept
{
    if (orderFade == 0)
        return 1.0f;
    if (orderFade == orderFadeLength && activeRoute != requested)
    {
        if (activeRoute.split.active() || requested.split.active())
            routeWarmup = latency;
        applyRoute(requested);
    }
    if (routeWarmup != 0)
    {
        --routeWarmup;
        return 0.0f;
    }
    const auto gain = static_cast<float>(std::abs(orderFade - orderFadeLength)) / orderFadeLength;
    --orderFade;
    return gain;
}

Stereo Engine::processEffect(Slot slot, Stereo input) noexcept
{
    const auto stage = index(slot);
    const auto effect = effectOf(slot);
    auto& bank = banks[bankOf(slot)];
    auto dry = input;
    switch (effect)
    {
        case Effect::drive: dry = bank.driveAlignment.tick(input); break;
        case Effect::amp: dry = bank.model.dry.tick(input); break;
        case Effect::cabinet: dry = bank.cabinet.dry.tick(input); break;
        default: break;
    }
    if (!started[stage])
        return dry;

    auto processed = input;
    switch (effect)
    {
        case Effect::gate: processed = bank.gate.process(input); break;
        case Effect::compressor: processed = bank.compressor.process(input); break;
        case Effect::drive: processed = bank.drive.process(input); break;
        case Effect::amp:
        {
            const auto analog = bank.amp.process(input);
            processed = bank.model.process([input, analog](NamModel& model)
            {
                return model.loaded() ? model.process(input) : analog;
            });
            break;
        }
        case Effect::cabinet:
            processed = bank.cabinet.process([input](Cabinet& cabinet) { return cabinet.process(input); });
            break;
        case Effect::equalizer: processed = bank.equalizer.process(input); break;
        case Effect::chorus: processed = bank.chorus.process(input); break;
        case Effect::flanger: processed = bank.flanger.process(input); break;
        case Effect::phaser: processed = bank.phaser.process(input); break;
        case Effect::tremolo: processed = bank.tremolo.process(input); break;
        case Effect::harmonicTremolo: processed = bank.harmonicTremolo.process(input); break;
        case Effect::vibrato: processed = bank.vibrato.process(input); break;
        case Effect::rotary: processed = bank.rotary.process(input); break;
        case Effect::vibe: processed = bank.vibe.process(input); break;
        case Effect::autoPan: processed = bank.autoPan.process(input); break;
        case Effect::bucketBrigade: processed = bank.bucketBrigade.process(input); break;
        case Effect::tapeEcho: processed = bank.tapeEcho.process(input); break;
        case Effect::pingPong: processed = bank.pingPong.process(input); break;
        case Effect::delay: processed = bank.delay.process(input); break;
        case Effect::reverb: processed = bank.hall.process(input); break;
        case Effect::count: break;
    }
    return blend(dry, processed, enabled[stage].next());
}

void Engine::process(float* left, float* right, std::size_t frames, const Values& unbounded,
                     Order requestedOrder, double bpm, bool hostBypass) noexcept
{
    processRack(left, right, frames, unbounded, Values{},
                rackOrder(isValid(requestedOrder) ? requestedOrder : serialOrder), bpm, hostBypass);
}

void Engine::processRack(float* left, float* right, std::size_t frames, const Values& primary,
                         const Values& duplicates, RackOrder requestedOrder, double bpm, bool hostBypass,
                         ParallelSection split) noexcept
{
    if (!prepared || left == nullptr || frames == 0)
        return;
    const auto requested = isValid(requestedOrder) && split.valid(slotCount) ? Route { requestedOrder, split } : Route {};
    const std::array settings { bounded(primary), bounded(duplicates) };
    const auto tempo = std::isfinite(bpm) ? std::clamp(bpm, 30.0, 320.0) : 120.0;
    setTargets(settings, tempo, hostBypass, initial);

    if (initial)
        applyRoute(requested);
    else if (requested != activeRoute && orderFade == 0)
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

        const auto transition = transitionGain(requested);
        signal = processRoute(signal);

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
