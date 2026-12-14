#pragma once

#include <cstddef>
#include <functional>
#include <span>

namespace cyfrin
{
class Engine;
struct Preset;
struct RackPlayback;
struct Wave;

Wave renderOfflineAudio(Wave audio, std::size_t latency, std::size_t tailFrames,
                        const std::function<void(float*, float*, std::size_t)>& processBlock);

void renderOfflinePresetBlock(Engine& engine, float* left, float* right, std::size_t frames,
                              const Preset& preset, const RackPlayback& playback) noexcept;

Wave renderOfflinePreset(Wave audio, const Preset& preset,
                         std::span<const float> impulse = {}, std::size_t tailFrames = 0);
} // namespace cyfrin
