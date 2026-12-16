#include "core/audio/OfflinePresetRender.h"

#include "core/audio/Engine.h"
#include "core/audio/Tempo.h"
#include "core/graph/SignalRouting.h"
#include "core/serialization/Wave.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace cyfrin
{
namespace
{
void validateOfflineAudio(const Wave& audio)
{
    if (audio.left.empty() || (!audio.right.empty() && audio.right.size() != audio.left.size())
        || audio.rate < Engine::minimumSampleRate || audio.rate > Engine::maximumSampleRate)
        throw std::runtime_error("Expected a nonempty mono or stereo WAV from 22.05 to 192 kHz");
}

SlotMask renderMembership(const Preset& preset, const RackChain& chain)
{
    if (!preset.chain.empty())
        return chain.included;
    SlotMask enabled {};
    for (std::size_t effect = 0; effect < effectSwitches.size(); ++effect)
        if (param(preset.values, effectSwitches[effect]) >= 0.5f)
            enabled |= slotBit(primarySlot(static_cast<Effect>(effect)));
    return enabled;
}
} // namespace

std::size_t offlinePresetLatency(const Preset& preset, const RackPlayback& playback, double sampleRate) noexcept
{
    return Engine::latencyFor(CabinetConvolution::standard, renderMembership(preset, playback.chain),
                              sampleRate, param(preset.values, Param::studioGateLookahead) >= 0.5f);
}

void renderOfflinePresetBlock(Engine& engine, float* left, float* right, std::size_t frames,
                              const Preset& preset, const RackPlayback& playback) noexcept
{
    if (preset.chain.empty())
        engine.process(left, right, frames, preset.values);
    else
        engine.processRack(left, right, frames, preset.values, {}, playback, defaultTempo, false);
}

Wave renderOfflineAudio(Wave audio, std::size_t latency, std::size_t tailFrames,
                        const std::function<void(float*, float*, std::size_t)>& processBlock, std::size_t blockSize)
{
    validateOfflineAudio(audio);
    if (blockSize == 0)
        throw std::runtime_error("Offline render block size must be positive");
    const auto room = audio.left.max_size() - audio.left.size();
    if (latency > room || tailFrames > room - latency)
        throw std::runtime_error("Rendered WAV exceeds the frame limit");

    const auto paddedSize = audio.left.size() + tailFrames + latency;
    audio.left.resize(paddedSize);
    if (audio.right.empty())
        audio.right = audio.left;
    else
        audio.right.resize(paddedSize);

    for (std::size_t offset = 0; offset < paddedSize; offset += blockSize)
        processBlock(audio.left.data() + offset, audio.right.data() + offset, std::min(blockSize, paddedSize - offset));
    audio.left.erase(audio.left.begin(), audio.left.begin() + static_cast<std::ptrdiff_t>(latency));
    audio.right.erase(audio.right.begin(), audio.right.begin() + static_cast<std::ptrdiff_t>(latency));
    return audio;
}

Wave renderOfflinePreset(Wave audio, const Preset& preset, std::span<const float> impulse,
                         std::size_t tailFrames, std::size_t blockSize)
{
    validateOfflineAudio(audio);
    const RackPlayback playback { presetRack(preset) };
    const auto latency = offlinePresetLatency(preset, playback, audio.rate);
    Engine engine;
    engine.prepare(audio.rate, impulse, {}, preset.cabinet, preset.microphone);
    return renderOfflineAudio(std::move(audio), latency, tailFrames, [&](float* left, float* right, std::size_t frames)
    {
        renderOfflinePresetBlock(engine, left, right, frames, preset, playback);
    }, blockSize);
}
} // namespace cyfrin
