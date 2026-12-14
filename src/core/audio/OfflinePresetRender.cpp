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

void renderOfflinePresetBlock(Engine& engine, float* left, float* right, std::size_t frames,
                              const Preset& preset, const RackPlayback& playback) noexcept
{
    if (preset.chain.empty())
        engine.process(left, right, frames, preset.values);
    else
        engine.processRack(left, right, frames, preset.values, {}, playback, defaultTempo, false);
}

Wave renderOfflineAudio(Wave audio, std::size_t latency, std::size_t tailFrames,
                        const std::function<void(float*, float*, std::size_t)>& processBlock)
{
    validateOfflineAudio(audio);
    const auto room = audio.left.max_size() - audio.left.size();
    if (latency > room || tailFrames > room - latency)
        throw std::runtime_error("Rendered WAV exceeds the frame limit");

    const auto paddedSize = audio.left.size() + tailFrames + latency;
    audio.left.resize(paddedSize);
    if (audio.right.empty())
        audio.right = audio.left;
    else
        audio.right.resize(paddedSize);

    constexpr std::size_t blockSize = 128;
    for (std::size_t offset = 0; offset < paddedSize; offset += blockSize)
        processBlock(audio.left.data() + offset, audio.right.data() + offset, std::min(blockSize, paddedSize - offset));
    audio.left.erase(audio.left.begin(), audio.left.begin() + static_cast<std::ptrdiff_t>(latency));
    audio.right.erase(audio.right.begin(), audio.right.begin() + static_cast<std::ptrdiff_t>(latency));
    return audio;
}

Wave renderOfflinePreset(Wave audio, const Preset& preset, std::span<const float> impulse, std::size_t tailFrames)
{
    validateOfflineAudio(audio);
    const RackPlayback playback { presetRack(preset) };
    const auto latency = Engine::latencyFor(CabinetConvolution::standard, renderMembership(preset, playback.chain),
                                            audio.rate, param(preset.values, Param::studioGateLookahead) >= 0.5f);
    Engine engine;
    engine.prepare(audio.rate, impulse, {}, preset.cabinet);
    return renderOfflineAudio(std::move(audio), latency, tailFrames, [&](float* left, float* right, std::size_t frames)
    {
        renderOfflinePresetBlock(engine, left, right, frames, preset, playback);
    });
}
} // namespace cyfrin
