#include "features/analyzer/StudioToneCalibration.h"

#include "core/audio/OfflinePresetRender.h"
#include "features/recorder/TakeReamp.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <stdexcept>

namespace cyfrin
{
namespace
{
void checkStop(std::stop_token stop)
{
    if (stop.stop_requested())
        throw std::runtime_error("Calibration canceled.");
}

Wave renderStudioRig(const Wave& audio, Values controls, const ReampRig& rig,
                     std::size_t tailFrames, std::stop_token stop, const ToneRigCandidate* candidate = nullptr)
{
    checkStop(stop);
    auto assets = rig.prepareAssets ? rig.prepareAssets(static_cast<int>(audio.rate)) : Engine::RigAssets {};
    if (candidate != nullptr)
    {
        controls[index(Param::ampModel)] = static_cast<float>(index(candidate->amp));
        if (candidate->cabinet != rig.primaryCabinet.model)
            assets.cabinets[bankOf(Slot::cabinet)] = Engine::prepareCabinet(audio.rate, {}, { candidate->cabinet }, rig.convolution);
    }
    auto engine = std::make_unique<Engine>();
    engine->prepareRig(audio.rate, std::move(assets), rig.convolution);
    engine->setCabinetOverrides(rig.cabinetOverrides);
    const auto latency = Engine::latencyFor(rig.convolution, rig.playback.chain.included, audio.rate);
    const juce::ScopedNoDenormals noDenormals;
    return renderOfflineAudio(audio, latency, tailFrames, [&](float* left, float* right, std::size_t frames)
    {
        checkStop(stop);
        engine->processRack(left, right, frames, controls, rig.duplicates, rig.playback, rig.tempo, rig.midiBypass);
    });
}

Wave resampleComparison(Wave audio, unsigned rate, std::stop_token stop)
{
    if (audio.rate == rate)
        return audio;

    const auto ratio = static_cast<double>(audio.rate) / rate;
    const auto inputFrames = static_cast<int>(audio.left.size());
    const auto frames = static_cast<int>(std::lround(inputFrames / ratio));
    float* input[] { audio.left.data(), audio.right.data() };
    juce::AudioBuffer<float> inputView(input, 2, inputFrames);
    juce::MemoryAudioSource source(inputView, false);
    juce::ResamplingAudioSource resampler(&source, false, 2);
    constexpr int blockSize = 4096;
    resampler.setResamplingRatio(ratio);
    resampler.prepareToPlay(blockSize, rate);

    Wave result { rate, std::vector<float>(static_cast<std::size_t>(frames)), std::vector<float>(static_cast<std::size_t>(frames)) };
    float* output[] { result.left.data(), result.right.data() };
    juce::AudioBuffer<float> outputView(output, 2, frames);
    const juce::ScopedNoDenormals noDenormals;
    for (int offset = 0; offset < frames; offset += blockSize)
    {
        checkStop(stop);
        resampler.getNextAudioBlock({ &outputView, offset, std::min(blockSize, frames - offset) });
    }
    return result;
}

void validateStudioRig(const ReampRig& rig)
{
    if (!rig.playback.chain.valid())
        throw std::runtime_error("The current signal chain is invalid.");
    if (rig.midiBypass || rig.primary[index(Param::bypass)] >= 0.5f || rig.primary[index(Param::mix)] <= 0.0f)
        throw std::runtime_error("Enable the rig and turn up the processed blend before matching.");
}

void validateRankingRig(const ReampRig& rig)
{
    validateStudioRig(rig);
    if (!rig.hasPrimaryCircuitAmp() || !rig.hasPrimaryModeledCabinet())
        throw std::runtime_error("Rig ranking needs an enabled primary circuit amp and modeled cabinet.");
}

ToneComparison buildStudioComparison(const Wave& dry, DryPassage passage, const ReampRig& rig,
                                     const Values& after, const ToneRigCandidate* candidate,
                                     unsigned playbackRate, std::stop_token stop)
{
    checkStop(stop);
    if (playbackRate < Engine::minimumSampleRate || playbackRate > Engine::maximumSampleRate)
        throw std::runtime_error("Start audio at a supported sample rate to preview the comparison.");

    const auto prepared = prepareDryPassage(dry, passage);
    const auto render = [&](const Values& controls, const ToneRigCandidate* substitute)
    {
        auto audio = renderStudioRig(prepared.audio, controls, rig, toneComparisonTailSeconds * dry.rate, stop, substitute);
        for (auto* channel : { &audio.left, &audio.right })
            channel->erase(channel->begin(), channel->begin() + static_cast<std::ptrdiff_t>(prepared.preRollFrames));
        return resampleComparison(std::move(audio), playbackRate, stop);
    };
    ToneComparison comparison { render(rig.primary, nullptr), render(after, candidate) };
    const auto phraseFrames = static_cast<std::size_t>(std::llround(static_cast<double>(passage.frameCount) * playbackRate / dry.rate));
    comparison.levels = matchToneComparisonLevel(comparison.before, comparison.after, phraseFrames);
    checkStop(stop);
    return comparison;
}
} // namespace

ToneCalibration calibrateStudioRig(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                                    const ReampRig& rig, std::stop_token stop,
                                    const std::function<void(unsigned)>& onRender)
{
    validateStudioRig(rig);
    checkStop(stop);
    const auto render = [&](const Wave& audio, const Values& controls) { return renderStudioRig(audio, controls, rig, 0, stop); };
    auto result = calibrateRigFromReference(reference, dry, passage, rig.primary, rig.hasPrimaryCircuitAmp(), render, onRender);
    checkStop(stop);
    return result;
}

ToneComparison renderStudioComparison(const Wave& dry, DryPassage passage, const ReampRig& rig,
                                      const Values& calibrated, unsigned playbackRate, std::stop_token stop)
{
    return buildStudioComparison(dry, passage, rig, calibrated, nullptr, playbackRate, stop);
}

ToneRigRanking rankStudioRigs(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                              const ReampRig& rig, std::stop_token stop, const std::function<void(unsigned)>& onRender)
{
    validateRankingRig(rig);
    checkStop(stop);
    const auto render = [&](const Wave& audio, const ToneRigCandidate& candidate)
    {
        return renderStudioRig(audio, rig.primary, rig, 0, stop, &candidate);
    };
    auto result = rankToneRigModels(reference, dry, passage, ampModelFor(param(rig.primary, Param::ampModel)),
                                    rig.primaryCabinet.model, render, onRender);
    checkStop(stop);
    return result;
}

ToneComparison renderRankedStudioComparison(const Wave& dry, DryPassage passage, const ReampRig& rig,
                                            const ToneRigCandidate& candidate, unsigned playbackRate, std::stop_token stop)
{
    validateRankingRig(rig);
    return buildStudioComparison(dry, passage, rig, rig.primary, &candidate, playbackRate, stop);
}
} // namespace cyfrin
