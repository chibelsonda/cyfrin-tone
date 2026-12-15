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

/// Render audio and the specified tail through a caller-supplied block function, discarding the processing latency in samples.
Wave renderOfflineAudio(Wave audio, std::size_t latency, std::size_t tailFrames,
                        const std::function<void(float*, float*, std::size_t)>& processBlock);

/// Render one block of the selected portable preset through a prepared offline engine.
void renderOfflinePresetBlock(Engine& engine, float* left, float* right, std::size_t frames,
                              const Preset& preset, const RackPlayback& playback) noexcept;

/// Create an independent engine and render the preset for the supplied audio and cabinet response.
Wave renderOfflinePreset(Wave audio, const Preset& preset,
                         std::span<const float> impulse = {}, std::size_t tailFrames = 0);
} // namespace cyfrin
