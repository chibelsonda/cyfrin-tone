#include "core/audio/Engine.h"
#include "core/audio/Spillover.h"
#include "core/audio/Tempo.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace cyfrin
{
namespace
{
static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<unsigned>::is_always_lock_free);

struct BlockLevel
{
    void add(float sample) noexcept
    {
        peak = std::max(peak, std::abs(sample));
        squares += static_cast<double>(sample) * sample;
    }

    MeterReading::Channel read(double frameCount) const noexcept
    {
        return { peak, static_cast<float>(std::sqrt(squares / frameCount)) };
    }

    float peak = 0;
    double squares = 0;
};

constexpr std::array ampSlots { Slot::amp, Slot::amp2 };
static_assert(ampSlots.size() == bankCount);
struct LatencyPedal { Slot slot; Param enabled; };
constexpr std::array latencyPedals {
    LatencyPedal { Slot::throughZeroFlanger, Param::throughZeroFlangerOn },
    LatencyPedal { Slot::throughZeroFlanger2, Param::throughZeroFlangerOn },
    LatencyPedal { Slot::polyphonicPitch, Param::polyPitchOn },
    LatencyPedal { Slot::polyphonicPitch2, Param::polyPitchOn },
    LatencyPedal { Slot::studioGate, Param::studioGateLookahead },
    LatencyPedal { Slot::studioGate2, Param::studioGateLookahead }
};
constexpr auto latencyPedalMask = []
{
    SlotMask mask;
    for (const auto& pedal : latencyPedals)
        mask |= slotBit(pedal.slot);
    return mask;
}();

constexpr unsigned bankBit(Slot slot) noexcept { return 1u << assetBank(slot); }

constexpr auto tailSlotMask = []
{
    auto mask = spilloverSlots;
    const auto append = [&](Effect effect)
    {
        mask |= slotBit(primarySlot(effect)) | slotBit(duplicateSlot(effect));
    };
    append(Effect::freeze);
    append(Effect::swell);
    append(Effect::feedbackSimulator);
    append(Effect::guitarSynth);
    return mask;
}();

float sanitized(float sample) noexcept
{
    return std::isfinite(sample) ? std::clamp(sample, -32.0f, 32.0f) : 0.0f;
}
// The rational knee leaves quiet samples alone and approaches the ceiling without a hard corner.
float protect(float sample) noexcept
{
    constexpr float knee = 0.80f;
    constexpr float ceiling = 0.98f;
    const auto excess = std::max(0.0f, std::abs(sample) - knee);
    return std::abs(sample) <= knee ? sample : std::copysign(knee + excess / (1 + excess / (ceiling - knee)), sample);
}
std::size_t studioLookaheadSamples(double rate) noexcept
{
    return static_cast<std::size_t>(std::lround(0.003 * rate));
}

SlotMask activeLatencyPedals(SlotMask members, bool studioLookahead, bool duplicateStudioLookahead) noexcept
{
    const auto excluded = (studioLookahead ? SlotMask {} : slotBit(Slot::studioGate))
                        | (duplicateStudioLookahead ? SlotMask {} : slotBit(Slot::studioGate2));
    return members & latencyPedalMask & ~excluded;
}

std::size_t stageLatency(Slot slot, std::size_t cabinetPartition, SlotMask latent, double rate) noexcept
{
    switch (effectOf(slot))
    {
        case Effect::drive:
        case Effect::amp: return OversampledWaveshaper::latency;
        case Effect::cabinet: return cabinetPartition;
        case Effect::throughZeroFlanger: return latent.test(index(slot)) ? ThroughZeroFlanger::referenceDelay(rate) : 0;
        case Effect::polyphonicPitch: return latent.test(index(slot)) ? PolyphonicPitch::latencyFor(rate) : 0;
        case Effect::studioGate: return latent.test(index(slot)) ? studioLookaheadSamples(rate) : 0;
        default: return 0;
    }
}

double supportedRate(double rate) noexcept
{
    return std::isfinite(rate) && rate >= Engine::minimumSampleRate && rate <= Engine::maximumSampleRate ? rate : 48000.0;
}

std::size_t pedalLatency(SlotMask members, double rate) noexcept
{
    std::size_t samples = 0;
    for (const auto& pedal : latencyPedals)
        samples += stageLatency(pedal.slot, 0, members, rate);
    return samples;
}
} // namespace

std::size_t Engine::latencyFor(CabinetConvolution mode, SlotMask members, double sampleRate,
                               bool studioLookahead, bool duplicateStudioLookahead) noexcept
{
    return latencyFor(mode) + pedalLatency(activeLatencyPedals(members, studioLookahead, duplicateStudioLookahead),
                                          supportedRate(sampleRate));
}

std::size_t Engine::configuredLatency(SlotMask members, bool lookahead, bool duplicateStudioLookahead) const noexcept
{
    return baseRigLatency + pedalLatency(activeLatencyPedals(members, lookahead, duplicateStudioLookahead), sampleRate);
}

std::size_t Engine::maximumRackLatency() const noexcept
{
    return latency + 2 * (OversampledWaveshaper::latency + Convolver::partitionSize)
        + rigBankCount * NamRateConverter::maximumLatency + pedalLatency(latencyPedalMask, sampleRate);
}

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
Stereo Engine::AssetVoice<Resource, Latency>::process(Render render, std::size_t latencySamples) noexcept
{
    auto output = render(resource.current());
    if (auto* replacement = resource.replacement())
    {
        const auto incoming = render(*replacement);
        if (fade >= latencySamples)
            output = blend(output, incoming, static_cast<float>(fade - latencySamples)
                          / static_cast<float>(assetFadeLength - latencySamples));
        if (++fade > assetFadeLength)
            resource.finish();
    }
    return output;
}

std::unique_ptr<Cabinet> Engine::prepareCabinet(double rate, std::span<const float> impulse,
                                                CabinetVoicing voicing, CabinetConvolution mode)
{
    auto result = std::make_unique<Cabinet>();
    if (impulse.empty())
    {
        const auto primary = cabinetImpulse(rate, voicing.model, voicing.microphone, voicing.primaryAdjustment);
        const auto secondary = voicing.blendMicrophone && supportsCabinetMicrophone(voicing.model, *voicing.blendMicrophone)
            ? cabinetImpulse(rate, voicing.model, *voicing.blendMicrophone, voicing.secondaryAdjustment) : std::vector<float>{};
        const auto room = cabinetRoomImpulse(rate, voicing.model);
        result->prepare(rate, primary, secondary, mode, room);
    }
    else
        result->prepare(rate, impulse, {}, mode);
    return result;
}

std::unique_ptr<ConvolutionReverb> Engine::prepareReverb(double rate, const Wave& impulse)
{
    auto reverb = std::make_unique<ConvolutionReverb>();
    reverb->prepare(rate, impulse.left.empty() ? chamberImpulse(rate) : impulse);
    return reverb;
}

Engine::RigVoice& Engine::rigVoice(std::size_t bank) noexcept
{
    if (bank < bankCount)
        return banks[bank];
    return paths->extra[bank - bankCount];
}

void Engine::configureExtra(const PathGraph::Strip& strip, bool immediate) noexcept
{
    auto& voice = paths->extra[strip.rig - 1];
    auto controls = defaults();
    const auto& settings = activeRoute.graph.rigControls[strip.rig - 1];
    for (unsigned i = 0; i < settings.size(); ++i)
        controls[index(PathGraph::rigParams[i])] = settings[i];
    controls[index(Param::ampModel)] = static_cast<float>(strip.model);
    controls[index(Param::ampGain)] = strip.drive;
    controls[index(Param::ampMaster)] = strip.master;
    controls[index(Param::cabLevel)] = strip.cabLevel;
    update(voice.ampPower, controls[index(Param::ampOn)], immediate);
    update(voice.cabPower, controls[index(Param::cabOn)], immediate);
    voice.amp.configure(controls, immediate);
    const auto cab = [&](Cabinet& cabinet, bool reset) { cabinet.configure(controls, reset); };
    const auto nam = [&](NamModel& model, bool reset) { model.configure(controls, sampleRate, reset); };
    cab(voice.cabinet.resource.current(), immediate);
    nam(voice.model.resource.current(), immediate || voice.configureModelImmediately);
    voice.configureModelImmediately = false;
    voice.cabinet.begin(cab);
    voice.model.begin(nam);
}

Stereo Engine::renderExtraAmp(unsigned rig, Stereo input) noexcept
{
    auto& voice = paths->extra[rig - 1];
    const auto latencySamples = OversampledWaveshaper::latency + voice.conversionLatency;
    const auto circuit = voice.amp.process(input);
    const auto amp = voice.model.process([&](NamModel& model)
    {
        return model.loaded() ? model.process(input) : circuit;
    }, latencySamples);
    return blend(voice.model.dry.tick(input, latencySamples), amp, voice.ampPower.next());
}

Stereo Engine::renderExtraCabinet(unsigned rig, Stereo signal, bool stereo) noexcept
{
    auto& voice = paths->extra[rig - 1];
    const auto cabinet = voice.cabinet.process([&](Cabinet& cab) { return cab.process(signal, stereo); }, cabinetPartition);
    return blend(voice.cabinet.dry.tick(signal, cabinetPartition), cabinet, voice.cabinetGuard.next() * voice.cabPower.next());
}

void Engine::publishCabinet(std::unique_ptr<Cabinet> replacement, Slot slot) noexcept
{
    if (assetEffect(slot) == Effect::cabinet)
        rigVoice(assetBank(slot)).cabinet.resource.publish(std::move(replacement));
}

void Engine::replaceModel(std::unique_ptr<NamModel> replacement, Slot slot) noexcept
{
    if (assetEffect(slot) != Effect::amp || replacement == nullptr)
        return;
    auto& bank = rigVoice(assetBank(slot));
    const auto delay = replacement->conversionLatency();
    if (bank.conversionLatency == delay)
    {
        bank.model.resource.publish(std::move(replacement));
        return;
    }

    // Only aligned voices can crossfade. Commit a different delay with its routing in one swap.
    if (assetBank(slot) < bankCount)
        baseRigLatency = baseRigLatency - bank.conversionLatency + delay;
    bank.conversionLatency = delay;
    bank.model.reset(std::move(replacement));
    bank.configureModelImmediately = true;
    resetRoutingAlignment();
    applyRoute(activeRoute);
    // Fill the new alignment taps before fading the processed rig back in.
    routeWarmup = rigLatency;
    orderFade = orderFadeLength;
}

void Engine::keepCabinetWithCapture(Slot slot, bool keep) noexcept
{
    if (assetEffect(slot) != Effect::cabinet)
        return;
    const auto mask = bankBit(slot);
    if (keep)
        keptCabinets.fetch_or(mask, std::memory_order_relaxed);
    else
        keptCabinets.fetch_and(~mask, std::memory_order_relaxed);
}

bool Engine::cabinetAutoBypassed(Slot slot) const noexcept
{
    return assetEffect(slot) == Effect::cabinet && (autoBypassedCabinets.load(std::memory_order_relaxed) & bankBit(slot)) != 0;
}

void Engine::publishReverb(std::unique_ptr<ConvolutionReverb> replacement, Slot slot)
{
    if (replacement != nullptr && effectOf(slot) == Effect::convolutionReverb)
    {
        const auto bank = bankOf(slot);
        banks[bank].convolution.resource.publish(makeConvolutionAsset(std::move(replacement), bank,
                                                                      retainedSpillover != nullptr));
    }
}

void Engine::prepare(double rate, std::span<const float> impulse, std::unique_ptr<NamModel> capture,
                     CabinetModel cabinet, CabinetMicrophone microphone)
{
    RigAssets assets;
    if (!impulse.empty() || cabinet != CabinetModel::foundry || microphone != CabinetMicrophone::factory)
        assets.cabinets.front() = prepareCabinet(supportedRate(rate), impulse, { cabinet, microphone });
    assets.models.front() = std::move(capture);
    prepareRig(rate, std::move(assets));
}

void Engine::prepareRig(double rate, RigAssets assets, CabinetConvolution mode, bool reserveRetainedSpillover)
{
    prepared = false;
    sampleRate = supportedRate(rate);
    cabinetPartition = cabinetConvolutionInfo(mode).partitionSize;
    baseRigLatency = rigLatency = previousRigLatency = latencyFor(mode);
    dryLatencyFade = 0;
    const auto maximumLatency = maximumRackLatency();
    preparePaths(maximumLatency);
    for (auto i = bankCount; i < rigBankCount; ++i)
    {
        auto& voice = rigVoice(i);
        auto& cabinet = assets.cabinets[i];
        auto& model = assets.models[i];
        voice.cabinet.reset(cabinet ? std::move(cabinet) : prepareCabinet(sampleRate, {}, {}, mode));
        voice.conversionLatency = model ? model->conversionLatency() : 0;
        voice.model.reset(model ? std::move(model) : std::make_unique<NamModel>());
        for (auto* smoother : { &voice.cabinetGuard, &voice.ampPower, &voice.cabPower })
            smoother->coefficient = timeCoefficient(8, sampleRate);
    }
    dryAlignment.prepare(maximumLatency);
    for (auto& path : spilloverAlignment)
        for (auto& stage : path)
            for (auto& channel : stage)
                channel.prepare(maximumLatency);
    gateKeyHistory.prepare(maximumLatency);
    splitKeyHistory.prepare(maximumLatency);
    externalKeyHistory.prepare(maximumLatency);
    for (auto& alignment : studioLookahead)
        alignment.prepare(studioLookaheadSamples(sampleRate));
    for (auto& alignment : splitAlignment)
        alignment.prepare(maximumLatency);
    const auto factoryRoom = std::any_of(assets.reverbs.begin(), assets.reverbs.end(),
        [](const auto& reverb) { return reverb == nullptr; }) ? chamberImpulse(sampleRate) : Wave {};
    for (std::size_t i = 0; i < banks.size(); ++i)
    {
        auto& bank = banks[i];
        auto& impulse = assets.cabinets[i];
        auto& capture = assets.models[i];
        auto& reverb = assets.reverbs[i];
        bank.cabinet.reset(impulse != nullptr ? std::move(impulse) : prepareCabinet(sampleRate, {}, {}, mode));
        bank.cabinetGuard.coefficient = timeCoefficient(8, sampleRate);
        bank.conversionLatency = capture != nullptr ? capture->conversionLatency() : 0;
        baseRigLatency += bank.conversionLatency;
        bank.model.reset(capture != nullptr ? std::move(capture) : std::make_unique<NamModel>());
        bank.configureModelImmediately = false;
        if (reverb == nullptr)
            reverb = prepareReverb(sampleRate, factoryRoom);
        bank.convolution.resource.reset(makeConvolutionAsset(std::move(reverb), i, reserveRetainedSpillover));
        bank.convolution.remaining = bank.convolution.fadeOutFrames = bank.convolution.releaseRemaining = 0;
        bank.amp.prepare(sampleRate);
        bank.driveAlignment = {};
        bank.gate.prepare(sampleRate);
        bank.standardGate.prepare(sampleRate);
        bank.hardGate.prepare(sampleRate);
        bank.softGate.prepare(sampleRate);
        bank.adaptiveGate.prepare(sampleRate);
        bank.studioGate.prepare(sampleRate);
        bank.keyedGate.prepare(sampleRate);
        bank.quietSpectrum.prepare(sampleRate);
        bank.compressor.prepare(sampleRate);
        bank.opticalCompressor.prepare(sampleRate);
        bank.fetCompressor.prepare(sampleRate);
        bank.guitarSustainer.prepare(sampleRate);
        bank.noiseSuppressor.prepare(sampleRate);
        bank.volumePedal.prepare(sampleRate);
        bank.expander.prepare(sampleRate);
        bank.limiter.prepare(sampleRate);
        bank.cleanBoost.prepare(sampleRate);
        bank.drive.prepare(sampleRate);
        bank.transparentOverdrive.prepare(sampleRate);
        bank.bluesOverdrive.prepare(sampleRate);
        bank.midBoostOverdrive.prepare(sampleRate);
        bank.britishDistortion.prepare(sampleRate);
        bank.hardClipDistortion.prepare(sampleRate);
        bank.modernDistortion.prepare(sampleRate);
        bank.metalDistortion.prepare(sampleRate);
        bank.siliconFuzz.prepare(sampleRate);
        bank.germaniumFuzz.prepare(sampleRate);
        bank.octaveFuzz.prepare(sampleRate);
        bank.tubeSaturation.prepare(sampleRate);
        bank.tapeSaturation.prepare(sampleRate);
        bank.cleanCrunch.prepare(sampleRate);
        bank.redvaleDriveOne.prepare(sampleRate);
        bank.redvaleDriveTwo.prepare(sampleRate);
        bank.equalizer.prepare(sampleRate);
        bank.graphicEqualizer.prepare(sampleRate);
        bank.toneStackEqualizer.prepare(sampleRate);
        bank.tenBandEqualizer.prepare(sampleRate);
        bank.highPassFilter.prepare(sampleRate);
        bank.lowPassFilter.prepare(sampleRate);
        bank.wah.prepare(sampleRate);
        bank.autoWah.prepare(sampleRate);
        bank.envelopeFilter.prepare(sampleRate);
        bank.resonantFilter.prepare(sampleRate);
        bank.acousticSimulator.prepare(sampleRate);
        bank.chorus.prepare(sampleRate);
        bank.analogChorus.prepare(sampleRate);
        bank.dimensionChorus.prepare(sampleRate);
        bank.redvaleChorus.prepare(sampleRate);
        bank.flanger.prepare(sampleRate);
        bank.throughZeroFlanger.prepare(sampleRate);
        bank.phaser.prepare(sampleRate);
        bank.multiStagePhaser.prepare(sampleRate);
        bank.tremolo.prepare(sampleRate);
        bank.harmonicTremolo.prepare(sampleRate);
        bank.vibrato.prepare(sampleRate);
        bank.rotary.prepare(sampleRate);
        bank.vibe.prepare(sampleRate);
        bank.autoPan.prepare(sampleRate);
        bank.octaver.prepare(sampleRate);
        bank.pitchShifter.prepare(sampleRate);
        bank.detune.prepare(sampleRate);
        bank.harmonizer.prepare(sampleRate);
        bank.expressionPitch.prepare(sampleRate);
        bank.polyphonicPitch.prepare(sampleRate);
        bank.freeze.prepare(sampleRate);
        bank.swell.prepare(sampleRate);
        bank.feedbackSimulator.prepare(sampleRate);
        bank.guitarSynth.prepare(sampleRate);
        bank.stereoWidth.prepare(sampleRate);
        bank.phaseInverter.prepare(sampleRate);
        bank.stereoBalance.prepare(sampleRate);
        bank.timeEffects.prepare(sampleRate);
    }
    if (reserveRetainedSpillover)
    {
        retainedSpillover = std::make_unique<std::array<TimeEffects, bankCount>>();
        for (auto& bank : *retainedSpillover)
            bank.prepare(sampleRate);
    }
    else
        retainedSpillover.reset();
    started.fill(false);
    for (auto* control : { &inputGain, &outputGain, &wet, &protection, &branchBlend })
        control->coefficient = timeCoefficient(7, sampleRate);
    rigLatency = previousRigLatency = baseRigLatency;
    branchMixer.prepare(sampleRate);
    abyRouter.prepare(sampleRate);
    for (auto& smoother : enabled)
        smoother.coefficient = timeCoefficient(8, sampleRate);
    for (auto* meters : { &inputMeters, &outputMeters })
        for (auto& meter : *meters)
            meter.store({});
    for (auto& meter : dynamicsMeters)
        meter.store(0.0f, std::memory_order_relaxed);
    for (auto* readings : { &autoWahPositions, &envelopeFilterCutoffs })
        for (auto& reading : *readings)
            reading.store(0.0f, std::memory_order_relaxed);
    activeRoute = {};
    retiringTail = {};
    pendingSpillover = {};
    pendingTailHandoff = {};
    pendingSpilloverGain = 1.0f;
    seenTailRecall = appliedTailRecall = 0;
    recallSpilloverEq = {};
    autoBypassedCabinets.store(0, std::memory_order_relaxed);
    orderFade = 0;
    routeWarmup = 0;
    initial = true;
    prepared = true;
}

void Engine::setTargets(const std::array<Values, bankCount>& settings, double bpm, bool hostBypass, bool immediate,
                        SlotMask heldTails) noexcept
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
    branchMixer.configure(values, immediate || (!activeRoute.split.active() && !activeRoute.graph.active()));
    abyRouter.configure(abyModeFor(param(values, Param::abyMode)), immediate || (!activeRoute.split.active() && !activeRoute.graph.active()));
    for (std::size_t i = 0; i < enabled.size(); ++i)
    {
        if (heldTails.test(i))
            continue;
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
        bank.standardGate.configure(controls, immediate);
        bank.hardGate.configure(controls, immediate);
        bank.softGate.configure(controls, immediate);
        bank.adaptiveGate.configure(controls, immediate);
        bank.studioGate.configure(controls, immediate);
        bank.keyedGate.configure(controls, immediate);
        bank.quietSpectrum.configure(controls, immediate);
        bank.compressor.configure(controls);
        bank.opticalCompressor.configure(controls, immediate);
        bank.fetCompressor.configure(controls, immediate);
        bank.guitarSustainer.configure(controls, immediate);
        bank.noiseSuppressor.configure(controls, immediate);
        bank.volumePedal.configure(controls, immediate);
        bank.expander.configure(controls, immediate);
        bank.limiter.configure(controls, immediate);
        bank.cleanBoost.configure(controls, immediate);
        bank.drive.configure(controls, immediate);
        bank.transparentOverdrive.configure(controls, immediate);
        bank.bluesOverdrive.configure(controls, immediate);
        bank.midBoostOverdrive.configure(controls, immediate);
        bank.britishDistortion.configure(controls, immediate);
        bank.hardClipDistortion.configure(controls, immediate);
        bank.modernDistortion.configure(controls, immediate);
        bank.metalDistortion.configure(controls, immediate);
        bank.siliconFuzz.configure(controls, immediate);
        bank.germaniumFuzz.configure(controls, immediate);
        bank.octaveFuzz.configure(controls, immediate);
        bank.tubeSaturation.configure(controls, immediate);
        bank.tapeSaturation.configure(controls, immediate);
        bank.cleanCrunch.configure(controls, immediate);
        bank.redvaleDriveOne.configure(controls, immediate);
        bank.redvaleDriveTwo.configure(controls, immediate);
        bank.equalizer.configure(controls, immediate);
        bank.graphicEqualizer.configure(controls, immediate);
        bank.toneStackEqualizer.configure(controls, immediate);
        bank.tenBandEqualizer.configure(controls, immediate);
        bank.highPassFilter.configure(controls, immediate);
        bank.lowPassFilter.configure(controls, immediate);
        bank.wah.configure(controls, immediate);
        bank.autoWah.configure(controls, immediate);
        bank.envelopeFilter.configure(controls, immediate);
        bank.resonantFilter.configure(controls, immediate);
        bank.acousticSimulator.configure(controls, immediate);
        bank.chorus.configure(controls, immediate);
        bank.analogChorus.configure(controls, immediate);
        bank.dimensionChorus.configure(controls, immediate);
        bank.redvaleChorus.configure(controls, immediate);
        bank.flanger.configure(controls, immediate);
        bank.throughZeroFlanger.configure(controls, immediate);
        bank.phaser.configure(controls, immediate);
        bank.multiStagePhaser.configure(controls, immediate);
        bank.tremolo.configure(controls, immediate);
        bank.harmonicTremolo.configure(controls, immediate);
        bank.vibrato.configure(controls, immediate);
        bank.rotary.configure(controls, immediate);
        bank.vibe.configure(controls, immediate);
        bank.autoPan.configure(controls, immediate);
        bank.octaver.configure(controls, immediate);
        bank.pitchShifter.configure(controls, immediate);
        bank.detune.configure(controls, immediate);
        bank.harmonizer.configure(controls, immediate);
        bank.expressionPitch.configure(controls, immediate);
        bank.polyphonicPitch.configure(controls, immediate);
        bank.freeze.configure(controls, immediate);
        bank.swell.configure(controls, immediate);
        bank.feedbackSimulator.configure(controls, immediate);
        bank.guitarSynth.configure(controls, immediate);
        bank.stereoWidth.configure(controls, immediate);
        bank.phaseInverter.configure(controls, immediate);
        bank.stereoBalance.configure(controls, immediate);
        bank.timeEffects.configure(controls, bpm, immediate, heldTails, i != 0);
        bank.amp.configure(controls, immediate);
        const auto configureCabinet = [&controls](Cabinet& cabinet, bool reset) { cabinet.configure(controls, reset); };
        const auto configureModel = [this, &controls](NamModel& model, bool reset) { model.configure(controls, sampleRate, reset); };
        configureCabinet(bank.cabinet.resource.current(), immediate);
        configureModel(bank.model.resource.current(), bank.configureModelImmediately || immediate);
        bank.configureModelImmediately = false;
        if (bank.cabinet.begin(configureCabinet))
            started[index(i == 0 ? Slot::cabinet : Slot::cabinet2)] = true;
        if (bank.model.begin(configureModel))
            started[index(i == 0 ? Slot::amp : Slot::amp2)] = true;
        const auto reverbSlot = i == 0 ? Slot::convolutionReverb : Slot::convolutionReverb2;
        if (!heldTails.test(index(reverbSlot)))
            updateConvolution(reverbSlot, controls, immediate);
    }
}

void Engine::applyRoute(const Route& route) noexcept
{
    const auto removed = activeRoute.tailMembers & ~route.tailMembers;
    for (std::size_t stage = 0; stage < slotCount; ++stage)
    {
        if (!tailSlotMask.test(stage) || (retiringTail.members.test(stage) && !retiringTail.forked.test(stage)))
            continue;
        if (removed.test(stage) || activeRoute.tailRemovals[stage] != route.tailRemovals[stage])
        {
            resetTail(static_cast<Slot>(stage));
            started[stage] = route.tailMembers.test(stage) && enabled[stage].target > 0.0f;
        }
    }

    static_assert(latencyPedals.size() == std::tuple_size_v<decltype(route.latencyRemovals)>);
    for (std::size_t i = 0; i < latencyPedals.size(); ++i)
    {
        const auto slot = latencyPedals[i].slot;
        if (activeRoute.latencyMembers.test(index(slot)) == route.latencyMembers.test(index(slot))
            && activeRoute.latencyRemovals[i] == route.latencyRemovals[i])
            continue;
        auto& bank = banks[bankOf(slot)];
        if (effectOf(slot) == Effect::throughZeroFlanger)
            bank.throughZeroFlanger.reset();
        else if (effectOf(slot) == Effect::polyphonicPitch)
            bank.polyphonicPitch.reset();
        else
            studioLookahead[bankOf(slot)].reset();
    }
    activeRoute = route;
    rebuildRenderOrder();
    if (route.graph.active())
    {
        paths->timing = graphTiming(route.graph, route.latencyMembers);
        studioKey = paths->timing.studio;
        keyedKey = paths->timing.keyed;
        rigLatency = paths->timing.total;
        configurePaths(route.graph, true);
        return;
    }
    rigLatency = baseRigLatency + pedalLatency(route.latencyMembers, sampleRate);
    const auto& split = route.split;
    const auto track = [&](std::size_t begin, std::size_t end, std::array<unsigned, 2> sources)
    {
        for (auto i = begin; i < end; ++i)
        {
            const auto slot = route.order[i];
            if (effectOf(slot) == Effect::amp)
                for (auto& path : sources)
                    path |= bankBit(slot);
            if (effectOf(slot) == Effect::cabinet)
                cabinetSources[bankOf(slot)] = sources;
        }
        return sources;
    };
    // Measure upstream latency before adding each stage. A gate listens at the
    // same sample time as the signal entering its gain stage.
    const auto trackKeys = [&](std::size_t start, std::size_t end, std::size_t age,
                               std::optional<std::size_t> splitInput = {})
    {
        for (auto i = start; i < end; ++i)
        {
            const auto slot = route.order[i];
            const GateKeyPosition position { age, age - splitInput.value_or(age), splitInput.has_value() };
            if (effectOf(slot) == Effect::studioGate)
                studioKey[bankOf(slot)] = position;
            else if (effectOf(slot) == Effect::keyedGate)
                keyedKey[bankOf(slot)] = position;
            age += rackStageLatency(slot, route.latencyMembers);
        }
        return age;
    };
    if (!split.active())
    {
        track(0, slotCount, {});
        trackKeys(0, slotCount, 0);
        return;
    }
    const auto before = track(0, split.before, {});
    const auto middle = split.before + split.branchA;
    const auto a = track(split.before, middle, before);
    const auto b = track(middle, split.join(), before);
    track(split.join(), slotCount, { a.front(), b.front() });

    const auto prefixLatency = trackKeys(0, split.before, 0);
    const auto latencyA = trackKeys(split.before, middle, prefixLatency, prefixLatency) - prefixLatency;
    const auto latencyB = trackKeys(middle, split.join(), prefixLatency, prefixLatency) - prefixLatency;
    trackKeys(split.join(), slotCount, prefixLatency + latencyA + latencyB, prefixLatency);
    const auto longer = std::max(latencyA, latencyB);
    // Restore the latency of the former serial route after matching both branches.
    splitDelay = { longer - latencyA, longer - latencyB, std::min(latencyA, latencyB) };
}

std::size_t Engine::rackStageLatency(Slot slot, SlotMask latencyMembers) const noexcept
{
    const auto conversion = effectOf(slot) == Effect::amp ? banks[bankOf(slot)].conversionLatency : 0;
    return stageLatency(slot, cabinetPartition, latencyMembers, sampleRate) + conversion;
}

void Engine::updateCabinetBypass(bool immediate) noexcept
{
    unsigned combined = 0;
    for (const auto slot : ampSlots)
    {
        const auto& models = banks[bankOf(slot)].model.resource;
        const auto* incoming = models.replacement();
        if (enabled[index(slot)].target >= 0.5f
            && (models.current().includesCabinet() || (incoming != nullptr && incoming->includesCabinet())))
            combined |= bankBit(slot);
    }

    unsigned bypassed = 0;
    const auto kept = cabinetOverrides();
    for (std::size_t i = 0; i < banks.size(); ++i)
    {
        const auto bit = 1u << i;
        const auto& upstream = cabinetSources[i];
        auto covered = (upstream.front() & combined) != 0 && (upstream.back() & combined) != 0;
        if (activeRoute.graph.active())
        {
            const auto sources = this->paths->timing.sources[i];
            covered = sources != 0;
            for (unsigned mask = 0; mask < (1u << bankCount); ++mask)
                if ((sources & (1u << mask)) && !(mask & combined))
                    covered = false;
        }
        const auto bypass = (kept & bit) == 0 && covered;
        auto& guard = banks[i].cabinetGuard;
        guard.target = bypass ? 0.0f : 1.0f;
        if (immediate)
            guard.setImmediate(guard.target);
        if (bypass)
            bypassed |= bit;
    }
    if (activeRoute.graph.active())
        for (auto i = bankCount; i < rigBankCount; ++i)
        {
            auto& voice = rigVoice(i);
            const auto& models = voice.model.resource;
            const auto* next = models.replacement();
            const auto bypass = voice.ampPower.target >= 0.5f && !(kept & (1u << i))
                && (models.current().includesCabinet() || (next && next->includesCabinet()));
            update(voice.cabinetGuard, bypass ? 0.0f : 1.0f, immediate);
            if (bypass)
                bypassed |= 1u << i;
        }
    autoBypassedCabinets.store(bypassed, std::memory_order_relaxed);
}

void Engine::replaceCabinets(RigAssets::Cabinets cabinets, CabinetConvolution mode,
                            const std::array<Values, bankCount>& controls) noexcept
{
    const auto partition = cabinetConvolutionInfo(mode).partitionSize;
    if (cabinetPartition == partition)
    {
        for (std::size_t i = 0; i < cabinets.size(); ++i)
            rigVoice(i).cabinet.resource.publish(std::move(cabinets[i]));
        return;
    }

    baseRigLatency = baseRigLatency - cabinetPartition * bankCount + partition * bankCount;
    cabinetPartition = partition;
    resetRoutingAlignment();
    for (std::size_t i = 0; i < cabinets.size(); ++i)
    {
        if (i < bankCount)
            cabinets[i]->configure(controls[i], true);
        rigVoice(i).cabinet.reset(std::move(cabinets[i]));
    }
    applyRoute(activeRoute);
}

void Engine::resetRoutingAlignment() noexcept
{
    // A cabinet partition or model conversion change can invalidate timing downstream of the shared input.
    if (retiringTail.sharedInput != slotCount)
        clearSpillover();
    dryLatencyFade = 0;
    dryAlignment.reset();
    gateKeyHistory.reset();
    splitKeyHistory.reset();
    externalKeyHistory.reset();
    for (auto& alignment : splitAlignment)
        alignment.reset();
}

void Engine::resetTail(Slot slot) noexcept
{
    auto& bank = banks[bankOf(slot)];
    const auto effect = effectOf(slot);
    if (algorithmicSpilloverSlots.test(index(slot)))
    {
        bank.timeEffects.reset(effect);
        return;
    }
    switch (effect)
    {
        case Effect::freeze: bank.freeze.reset(); break;
        case Effect::swell: bank.swell.reset(); break;
        case Effect::feedbackSimulator: bank.feedbackSimulator.reset(); break;
        case Effect::guitarSynth: bank.guitarSynth.reset(); break;
        case Effect::convolutionReverb:
            bank.convolution.remaining = bank.convolution.releaseRemaining = 0;
            bank.convolution.resource.retireDraining();
            bank.convolution.resource.current().active->reset();
            if (auto* replacement = bank.convolution.resource.replacement())
                replacement->active->reset();
            break;
        default: break;
    }
}

void Engine::rebuildRenderOrder() noexcept
{
    std::size_t count = 0;
    for (std::size_t position = 0; position < activeRoute.order.size(); ++position)
    {
        const auto slot = activeRoute.order[position];
        // A dormant latency-bearing stage still advances its dry alignment.
        if (started[index(slot)] || rackStageLatency(slot, activeRoute.latencyMembers) != 0)
            renderSlots[count++] = slot;
        renderOffsets[position + 1] = count;
    }
}

Stereo Engine::processRange(Stereo signal, std::size_t begin, std::size_t end, bool stereoOutput) noexcept
{
    const auto limit = renderOffsets[end];
    for (auto i = renderOffsets[begin]; i < limit; ++i)
        signal = processEffect(renderSlots[i], signal, stereoOutput);
    return signal;
}

Stereo Engine::processRoute(Stereo signal, bool stereoOutput, std::size_t sharedInput, Stereo returnSignal) noexcept
{
    const auto processOutput = [&](Stereo input, std::size_t begin)
    {
        if (sharedInput != slotCount)
        {
            input = processRange(input, begin, sharedInput, stereoOutput);
            // Advance each retained processor once, with the new route and the outgoing branch at the same input.
            input[0] += returnSignal[0];
            input[1] += returnSignal[1];
            begin = sharedInput;
        }
        return processRange(input, begin, slotCount, stereoOutput);
    };
    const auto amount = branchBlend.next();
    if (activeRoute.graph.active())
        return processPaths(signal, stereoOutput, abyRouter.position(amount));
    const auto& split = activeRoute.split;
    if (!split.active())
        return processOutput(signal, 0);

    const auto source = processRange(signal, 0, split.before, stereoOutput);
    currentSplitKey = source;
    const auto middle = split.before + split.branchA;
    const auto a = splitAlignment[0].tick(processRange(source, split.before, middle, stereoOutput), splitDelay[0]);
    const auto b = splitAlignment[1].tick(processRange(source, middle, split.join(), stereoOutput), splitDelay[1]);
    const auto joined = splitAlignment[2].tick(branchMixer.process(a, b, abyRouter.position(amount), stereoOutput), splitDelay[2]);
    const auto output = processOutput(joined, split.join());
    splitKeyHistory.tick(source, 0);
    return output;
}

// Switch routes at the zero-wet point, then let the new alignment buffers fill
// while output stays on the dry tap.
float Engine::transitionGain(const Route& requested, unsigned recallRevision,
                             const std::array<Values, bankCount>& incoming, double bpm) noexcept
{
    if (orderFade == 0)
        return 1.0f;
    if (orderFade == orderFadeLength && activeRoute != requested)
    {
        const auto warmup = activeRoute.graph.active() || requested.graph.active()
            || activeRoute.split.active() || requested.split.active()
            || activeRoute.latencyMembers != 0 || requested.latencyMembers != 0;
        previousRigLatency = rigLatency;
        startSpillover(incoming, bpm);
        appliedTailRecall = recallRevision;
        applyRoute(requested);
        if (warmup)
            // Spectral windows and flanger sweeps can reach beyond the compensated dry tap.
            routeWarmup = rigLatency + pedalLatency(requested.latencyMembers, sampleRate);
        if (previousRigLatency != rigLatency)
        {
            dryLatencyFade = orderFadeLength;
            routeWarmup = std::max(routeWarmup, static_cast<std::size_t>(dryLatencyFade));
        }
        updateCabinetBypass();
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

GateKeys Engine::gateKeys(const GateKeyPosition& position) const noexcept
{
    Stereo split {};
    if (position.group < PathGraph::maxGroups)
    {
        const auto& group = paths->junctions[position.group];
        split = group.key.tap(group.input, position.fromSplit);
    }
    else if (position.afterSplit)
        split = splitKeyHistory.tap(currentSplitKey, position.fromSplit);
    return { gateKeyHistory.tap(currentGateKey, position.upstream), split,
             externalKeyAvailable ? externalKeyHistory.tap(currentExternalKey, position.upstream) : Stereo {},
             position.afterSplit, externalKeyAvailable };
}

Stereo Engine::processEffect(Slot slot, Stereo input, bool stereoOutput) noexcept
{
    const auto stage = index(slot);
    const auto effect = effectOf(slot);
    auto& bank = banks[bankOf(slot)];
    if (effect == Effect::throughZeroFlanger)
        return activeRoute.latencyMembers.test(stage) ? bank.throughZeroFlanger.process(input, enabled[stage].next()) : input;
    if (effect == Effect::polyphonicPitch)
        return activeRoute.latencyMembers.test(stage) ? bank.polyphonicPitch.process(input, enabled[stage].next()) : input;

    auto dry = input;
    float gain = 1.0f;
    switch (effect)
    {
        case Effect::drive: dry = bank.driveAlignment.tick(input); break;
        case Effect::amp: dry = bank.model.dry.tick(input, OversampledWaveshaper::latency + bank.conversionLatency); break;
        case Effect::studioGate:
            if (activeRoute.latencyMembers.test(stage))
                dry = studioLookahead[bankOf(slot)].tick(input, studioLookaheadSamples(sampleRate));
            break;
        case Effect::cabinet:
            dry = bank.cabinet.dry.tick(input, cabinetPartition);
            gain = bank.cabinetGuard.next();
            break;
        default: break;
    }
    if (!started[stage])
        return dry;

    const auto renderTail = [&](auto& processor)
    {
        if (!activeRoute.tailMembers.test(stage))
            return input;
        return processor.process(input, enabled[stage].next());
    };
    auto processed = input;
    switch (effect)
    {
        case Effect::gate: processed = bank.gate.process(input); break;
        case Effect::standardGate: processed = bank.standardGate.process(input); break;
        case Effect::hardGate: processed = bank.hardGate.process(input); break;
        case Effect::softGate: processed = bank.softGate.process(input); break;
        case Effect::adaptiveGate: processed = bank.adaptiveGate.process(input); break;
        case Effect::studioGate:
            processed = bank.studioGate.process(input, gateKeys(studioKey[bankOf(slot)]), dry);
            break;
        case Effect::keyedGate:
            processed = bank.keyedGate.process(input, gateKeys(keyedKey[bankOf(slot)]), input);
            break;
        case Effect::spectralSuppressor: processed = bank.quietSpectrum.process(input); break;
        case Effect::compressor: processed = bank.compressor.process(input); break;
        case Effect::opticalCompressor: processed = bank.opticalCompressor.process(input); break;
        case Effect::fetCompressor: processed = bank.fetCompressor.process(input); break;
        case Effect::guitarSustainer: processed = bank.guitarSustainer.process(input); break;
        case Effect::noiseSuppressor: processed = bank.noiseSuppressor.process(input); break;
        case Effect::volumePedal: processed = bank.volumePedal.process(input); break;
        case Effect::expander: processed = bank.expander.process(input); break;
        case Effect::limiter: processed = bank.limiter.process(input); break;
        case Effect::cleanBoost: processed = bank.cleanBoost.process(input); break;
        case Effect::stereoWidth: processed = stereoOutput ? bank.stereoWidth.process(input) : input; break;
        case Effect::phaseInverter: processed = bank.phaseInverter.process(input); break;
        case Effect::stereoBalance: processed = bank.stereoBalance.process(input, stereoOutput); break;
        case Effect::drive: processed = bank.drive.process(input); break;
        case Effect::transparentOverdrive: processed = bank.transparentOverdrive.process(input); break;
        case Effect::bluesOverdrive: processed = bank.bluesOverdrive.process(input); break;
        case Effect::midBoostOverdrive: processed = bank.midBoostOverdrive.process(input); break;
        case Effect::britishDistortion: processed = bank.britishDistortion.process(input); break;
        case Effect::hardClipDistortion: processed = bank.hardClipDistortion.process(input); break;
        case Effect::modernDistortion: processed = bank.modernDistortion.process(input); break;
        case Effect::metalDistortion: processed = bank.metalDistortion.process(input); break;
        case Effect::siliconFuzz: processed = bank.siliconFuzz.process(input); break;
        case Effect::germaniumFuzz: processed = bank.germaniumFuzz.process(input); break;
        case Effect::octaveFuzz: processed = bank.octaveFuzz.process(input); break;
        case Effect::tubeSaturation: processed = bank.tubeSaturation.process(input); break;
        case Effect::tapeSaturation: processed = bank.tapeSaturation.process(input); break;
        case Effect::cleanCrunch: processed = bank.cleanCrunch.process(input); break;
        case Effect::redvaleDriveOne: processed = bank.redvaleDriveOne.process(input); break;
        case Effect::redvaleDriveTwo: processed = bank.redvaleDriveTwo.process(input); break;
        case Effect::amp:
        {
            const auto analog = bank.amp.process(input);
            const auto* incoming = bank.model.resource.replacement();
            processed = bank.model.process([input, analog](NamModel& model)
            {
                return model.loaded() ? model.process(input) : analog;
            }, OversampledWaveshaper::latency + bank.conversionLatency);
            if (incoming != nullptr && bank.model.resource.replacement() == nullptr)
                updateCabinetBypass();
            break;
        }
        case Effect::cabinet:
            processed = bank.cabinet.process([input, stereoOutput](Cabinet& cabinet) { return cabinet.process(input, stereoOutput); },
                                             cabinetPartition);
            break;
        case Effect::equalizer: processed = bank.equalizer.process(input); break;
        case Effect::graphicEq: processed = bank.graphicEqualizer.process(input); break;
        case Effect::toneStackEq: processed = bank.toneStackEqualizer.process(input); break;
        case Effect::tenBandEq: processed = bank.tenBandEqualizer.process(input); break;
        case Effect::highPass: processed = bank.highPassFilter.process(input); break;
        case Effect::lowPass: processed = bank.lowPassFilter.process(input); break;
        case Effect::wah: processed = bank.wah.process(input); break;
        case Effect::autoWah: processed = bank.autoWah.process(input); break;
        case Effect::envelopeFilter: processed = bank.envelopeFilter.process(input); break;
        case Effect::resonantFilter: processed = bank.resonantFilter.process(input); break;
        case Effect::acousticSimulator: processed = bank.acousticSimulator.process(input); break;
        case Effect::chorus: processed = bank.chorus.process(input); break;
        case Effect::analogChorus: processed = bank.analogChorus.process(input); break;
        case Effect::dimensionChorus: processed = bank.dimensionChorus.process(input); break;
        case Effect::redvaleChorus: processed = bank.redvaleChorus.process(input); break;
        case Effect::flanger: processed = bank.flanger.process(input); break;
        case Effect::phaser: processed = bank.phaser.process(input); break;
        case Effect::multiStagePhaser: processed = bank.multiStagePhaser.process(input); break;
        case Effect::tremolo: processed = bank.tremolo.process(input); break;
        case Effect::harmonicTremolo: processed = bank.harmonicTremolo.process(input); break;
        case Effect::vibrato: processed = bank.vibrato.process(input); break;
        case Effect::rotary: processed = bank.rotary.process(input); break;
        case Effect::vibe: processed = bank.vibe.process(input); break;
        case Effect::autoPan: processed = bank.autoPan.process(input); break;
        case Effect::octaver: processed = bank.octaver.process(input); break;
        case Effect::pitchShifter: processed = bank.pitchShifter.process(input); break;
        case Effect::detune: processed = bank.detune.process(input); break;
        case Effect::harmonizer: processed = bank.harmonizer.process(input); break;
        case Effect::expressionPitch: processed = bank.expressionPitch.process(input); break;
        case Effect::freeze: return renderTail(bank.freeze);
        case Effect::swell: return renderTail(bank.swell);
        case Effect::feedbackSimulator: return renderTail(bank.feedbackSimulator);
        case Effect::guitarSynth: return renderTail(bank.guitarSynth);
        case Effect::bucketBrigade:
        case Effect::tapeEcho:
        case Effect::pingPong:
        case Effect::reverseDelay:
        case Effect::multiTap:
        case Effect::duckingDelay:
        case Effect::modulatedDelay:
        case Effect::shimmerDelay:
        case Effect::delay:
        case Effect::digitalDelay:
        case Effect::reverb:
        case Effect::roomReverb:
        case Effect::plateReverb:
        case Effect::springReverb:
        case Effect::chamberReverb:
        case Effect::cathedralReverb:
        case Effect::ambientReverb:
        case Effect::shimmerReverb:
        case Effect::reverseReverb:
            return activeRoute.tailMembers.test(stage) ? processSpilloverEffect(slot, input) : input;
        case Effect::convolutionReverb:
            return activeRoute.tailMembers.test(stage) ? renderConvolution(slot, input) : input;
        case Effect::throughZeroFlanger:
        case Effect::polyphonicPitch:
        case Effect::count: break;
    }
    return blend(dry, processed, enabled[stage].next() * gain);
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
    auto requested = isValid(requestedOrder) && split.valid(slotCount)
        ? Route { requestedOrder, split, tailSlotMask } : Route { defaultRackOrder, {}, tailSlotMask };
    for (const auto& pedal : latencyPedals)
        if (param(isDuplicate(pedal.slot) ? duplicates : primary, pedal.enabled) >= 0.5f)
            requested.latencyMembers |= slotBit(pedal.slot);
    renderRack(left, right, frames, primary, duplicates, requested, bpm, hostBypass);
}

void Engine::processRack(float* left, float* right, std::size_t frames, const Values& primary,
                         const Values& duplicates, const RackPlayback& playback, double bpm, bool hostBypass,
                         RigInputTap tap, bool meterStereoInput, ExternalGateKey key) noexcept
{
    const auto& chain = playback.chain;
    if (!chain.valid())
        return;
    const auto latent = activeLatencyPedals(chain.included, param(primary, Param::studioGateLookahead) >= 0.5f,
                                            param(duplicates, Param::studioGateLookahead) >= 0.5f);
    Route requested { chain.order, chain.renderSection(), chain.included & tailSlotMask, latent };
    requested.installed = chain.included;
    requested.graph = chain.graph;
    if (requested.graph.active())
        requested.graph.automate(primary);
    for (std::size_t stage = 0; stage < slotCount; ++stage)
        if (tailSlotMask.test(stage))
            requested.tailRemovals[stage] = playback.removalRevisions[stage];
    for (std::size_t i = 0; i < latencyPedals.size(); ++i)
        requested.latencyRemovals[i] = playback.removalRevisions[index(latencyPedals[i].slot)];
    for (const auto slot : { Slot::equalizer, Slot::equalizer2 })
        requested.eqRemovals[bankOf(slot)] = playback.removalRevisions[index(slot)];
    renderRack(left, right, frames, chain.renderValues(primary), chain.renderValues(duplicates, true),
               requested, bpm, hostBypass, tap, meterStereoInput, key,
               playback.tailRecallRevision, playback.spilloverRemovals, playback.spilloverEq);
}

void Engine::renderRack(float* left, float* right, std::size_t frames, const Values& primary,
                        const Values& duplicates, const Route& requested, double bpm, bool hostBypass,
                        RigInputTap tap, bool meterStereoInput, ExternalGateKey key, unsigned recallRevision,
                        SlotMask spilloverRemovals, SlotMask spilloverEq) noexcept
{
    if (!prepared || left == nullptr || frames == 0)
        return;
    const std::array settings { bounded(primary), bounded(duplicates) };
    const auto tempo = std::isfinite(bpm) ? std::clamp(bpm, minimumTempo, maximumTempo) : defaultTempo;
    updateSpillover(requested, recallRevision, spilloverRemovals, spilloverEq, settings, right != nullptr);
    const auto heldTails = pendingSpillover | (retiringTail.members & ~retiringTail.forked);
    setTargets(settings, tempo, hostBypass, initial, heldTails);

    if (initial)
        applyRoute(requested);
    else
        rebuildRenderOrder();
    if (requested == activeRoute)
    {
        if (requested.graph.active() && activeRoute.graph != requested.graph)
        {
            activeRoute.graph = requested.graph;
            configurePaths(requested.graph, false);
        }
        activeRoute.installed = requested.installed;
        activeRoute.eqRemovals = requested.eqRemovals;
        appliedTailRecall = recallRevision;
    }
    else if (orderFade == 0)
        orderFade = orderFadeLength * 2;
    // A worker can publish new assets even when the routing and controls did not change.
    if (activeRoute.graph.active() && !initial)
        for (unsigned i = 0; i < activeRoute.graph.size; ++i)
        {
            const auto [kind, id] = activeRoute.graph.nodes[i];
            if (kind == PathGraph::Kind::path && activeRoute.graph.strips[id].rig)
                configureExtra(activeRoute.graph.strips[id], false);
        }
    updateCabinetBypass(initial);
    initial = false;

    const bool measurePaths = activeRoute.graph.active() || requested.graph.active();
    if (measurePaths)
        for (auto& lane : paths->lanes)
            lane.peaks = {};
    externalKeyAvailable = key.left != nullptr;
    std::array<BlockLevel, 2> inputLevels {}, outputLevels {};
    for (std::size_t i = 0; i < frames; ++i)
    {
        const Stereo raw { sanitized(left[i]), sanitized(right != nullptr && meterStereoInput ? right[i] : left[i]) };
        const auto transition = transitionGain(requested, recallRevision, settings, tempo);
        if (i < tap.latency.size())
            tap.latency[i] = static_cast<int>(rigLatency);
        const auto previousDry = dryLatencyFade > 0 ? dryAlignment.tap(raw, previousRigLatency) : Stereo {};
        auto dry = dryAlignment.tick(raw, rigLatency);
        if (dryLatencyFade > 0)
            dry = blend(previousDry, dry, 1.0f - static_cast<float>(dryLatencyFade--) / orderFadeLength);
        const auto gain = inputGain.next();
        Stereo signal { raw[0] * gain, raw[1] * gain };
        if (i >= tap.offset && i - tap.offset < tap.first.frames + tap.second.frames)
        {
            auto position = i - tap.offset;
            const auto first = position < tap.first.frames;
            const auto& destination = first ? tap.first : tap.second;
            if (!first)
                position -= tap.first.frames;
            destination.left[position] = signal[0];
            if (destination.right != nullptr)
                destination.right[position] = signal[1];
        }
        inputLevels[0].add(signal[0]);
        inputLevels[1].add(signal[1]);

        currentGateKey = signal;
        if (externalKeyAvailable)
            currentExternalKey = { sanitized(key.left[i]), sanitized(key.right != nullptr ? key.right[i] : key.left[i]) };
        else
            currentExternalKey = {};
        const auto sharedInput = retiringTail.sharedInput;
        const auto returnSignal = sharedInput != slotCount ? processSpillover() : Stereo {};
        signal = processRoute(signal, right != nullptr, sharedInput, returnSignal);
        const auto capture = [i, this](auto spans, const auto& sources)
        {
            for (std::size_t id = 0; id < std::min(spans.size(), sources.size()); ++id)
            {
                const auto& dest = spans[id];
                if (!dest.left || i >= dest.frames)
                    continue;
                const Stereo sample = activeRoute.graph.active() ? sources[id].captured : Stereo {};
                dest.left[i] = sample[0];
                if (dest.right)
                    dest.right[i] = sample[1];
            }
        };
        capture(tap.paths, paths->lanes);
        capture(tap.merges, paths->junctions);
        gateKeyHistory.tick(currentGateKey, 0);
        externalKeyHistory.tick(currentExternalKey, 0);

        const auto gainOut = outputGain.next();
        const auto protectionAmount = protection.next();
        const auto mix = wet.next();
        const auto wetMix = transition * mix;
        if (tap.auxiliary.left && tap.auxiliary.right && i < tap.auxiliary.frames)
        {
            // Monitor selected returns on the same input clock as the main processed output.
            const auto aux = activeRoute.graph.active() ? paths->auxiliary : Stereo {};
            tap.auxiliary.left[i] = std::clamp(sanitized(aux[0] * gainOut * wetMix), -1.0f, 1.0f);
            tap.auxiliary.right[i] = std::clamp(sanitized(aux[1] * gainOut * wetMix), -1.0f, 1.0f);
        }
        const auto tail = retiringTail.members != 0 && sharedInput == slotCount ? processSpillover() : Stereo {};
        Stereo output;
        for (std::size_t channel = 0; channel < signal.size(); ++channel)
        {
            const auto processed = sanitized(signal[channel] * gainOut);
            const auto spillover = tail[channel] * mix;
            if (spillover != 0.0f)
            {
                // Protect the sum once so a decay and a new note share headroom even during the routing dip.
                const auto mixed = sanitized(std::lerp(dry[channel], processed, wetMix) + spillover);
                output[channel] = std::lerp(mixed, protect(mixed), protectionAmount);
            }
            else
                output[channel] = std::lerp(dry[channel], std::lerp(processed, protect(processed), protectionAmount), wetMix);
        }
        left[i] = output[0];
        if (right != nullptr)
            right[i] = output[1];
        outputLevels[0].add(output[0]);
        outputLevels[1].add(output[1]);
    }
    if (measurePaths)
        for (unsigned id = 0; id < PathGraph::maxPaths; ++id)
            for (unsigned i = 0; i < 2; ++i)
                pathMeters[id][i].store(paths->lanes[id].peaks[i], std::memory_order_relaxed);
    const auto count = static_cast<double>(frames);
    inputMeters[0].store(inputLevels[0].read(count));
    inputMeters[1].store(right != nullptr && meterStereoInput ? inputLevels[1].read(count) : MeterReading::Channel {});
    outputMeters[0].store(outputLevels[0].read(count));
    outputMeters[1].store(right != nullptr ? outputLevels[1].read(count) : MeterReading::Channel {});
    constexpr std::array envelopeSlots { Slot::envelopeFilter, Slot::envelopeFilter2 };
    const auto publishDynamics = [this](Slot slot, float decibels)
    {
        const auto position = index(slot);
        const auto active = enabled[position].target > 0.0f && wet.target > 0.0f;
        dynamicsMeters[position].store(active ? decibels : 0.0f, std::memory_order_relaxed);
    };
    const auto publishNoise = [&](Slot slot, GateReadings reading)
    {
        const auto position = index(slot);
        noiseReadings[position - stereoBalanceSlotCount].publish(reading);
        publishDynamics(slot, reading.gainReductionDb);
    };
    for (std::size_t i = 0; i < banks.size(); ++i)
    {
        const auto slot = [i](Effect effect) { return i == 0 ? primarySlot(effect) : duplicateSlot(effect); };
        const auto& bank = banks[i];
        publishNoise(slot(Effect::standardGate), bank.standardGate.readings());
        publishNoise(slot(Effect::hardGate), bank.hardGate.readings());
        publishNoise(slot(Effect::softGate), bank.softGate.readings());
        publishNoise(slot(Effect::adaptiveGate), bank.adaptiveGate.readings());
        publishNoise(slot(Effect::studioGate), bank.studioGate.readings());
        publishNoise(slot(Effect::keyedGate), bank.keyedGate.readings());
        GateReadings spectrum;
        spectrum.noiseFloorDb = bank.quietSpectrum.noiseFloorDb();
        spectrum.gainReductionDb = bank.quietSpectrum.reductionDb();
        publishNoise(slot(Effect::spectralSuppressor), spectrum);
        autoWahPositions[i].store(banks[i].autoWah.position(), std::memory_order_relaxed);
        const auto cutoff = started[index(envelopeSlots[i])] ? banks[i].envelopeFilter.cutoff() : 0.0f;
        envelopeFilterCutoffs[i].store(cutoff, std::memory_order_relaxed);
        publishDynamics(i == 0 ? Slot::opticalCompressor : Slot::opticalCompressor2,
                         banks[i].opticalCompressor.gainReduction());
        publishDynamics(i == 0 ? Slot::fetCompressor : Slot::fetCompressor2, banks[i].fetCompressor.gainReduction());
        publishDynamics(i == 0 ? Slot::guitarSustainer : Slot::guitarSustainer2, banks[i].guitarSustainer.gainBoost());
        publishDynamics(i == 0 ? Slot::noiseSuppressor : Slot::noiseSuppressor2, banks[i].noiseSuppressor.hissReduction());
        publishDynamics(i == 0 ? Slot::expander : Slot::expander2, banks[i].expander.gainReduction());
        publishDynamics(i == 0 ? Slot::limiter : Slot::limiter2, banks[i].limiter.gainReduction());
    }
}

float Engine::dynamicsMeterDb(Slot slot) const noexcept
{
    const auto position = index(slot);
    return position < dynamicsMeters.size() ? dynamicsMeters[position].load(std::memory_order_relaxed) : 0.0f;
}

void Engine::AtomicGateReadings::publish(const GateReadings& reading) noexcept
{
    detector.store(reading.detectorDb, std::memory_order_relaxed);
    opening.store(reading.openingDb, std::memory_order_relaxed);
    closing.store(reading.closingDb, std::memory_order_relaxed);
    floor.store(reading.noiseFloorDb, std::memory_order_relaxed);
    open.store(reading.open, std::memory_order_relaxed);
    source.store(static_cast<unsigned>(reading.keySource), std::memory_order_relaxed);
    keyAvailable.store(reading.keyAvailable, std::memory_order_relaxed);
}

GateReadings Engine::gateReadings(Slot slot) const noexcept
{
    const auto position = index(slot);
    if (position < stereoBalanceSlotCount || position >= slotCount)
        return {};
    const auto& reading = noiseReadings[position - stereoBalanceSlotCount];
    return { reading.detector.load(std::memory_order_relaxed), reading.opening.load(std::memory_order_relaxed),
             reading.closing.load(std::memory_order_relaxed), dynamicsMeterDb(slot), reading.floor.load(std::memory_order_relaxed),
             reading.open.load(std::memory_order_relaxed),
             static_cast<GateKeySource>(reading.source.load(std::memory_order_relaxed)),
             reading.keyAvailable.load(std::memory_order_relaxed) };
}

MeterReading Engine::meters() const noexcept
{
    return { { inputMeters[0].load(), inputMeters[1].load() }, { outputMeters[0].load(), outputMeters[1].load() } };
}
} // namespace cyfrin
