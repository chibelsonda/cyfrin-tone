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

/// Return the sample latency of the stages installed by the preset in standard cabinet mode.
std::size_t offlinePresetLatency(const Preset& preset, const RackPlayback& playback, double sampleRate) noexcept;

/// Render audio and the specified tail, discarding the latency in samples. The callback receives up to blockSize frames at a time.
Wave renderOfflineAudio(Wave audio, std::size_t latency, std::size_t tailFrames,
                        const std::function<void(float*, float*, std::size_t)>& processBlock,
                        std::size_t blockSize = 128);

/// Render one block of the selected portable preset through a prepared offline engine.
void renderOfflinePresetBlock(Engine& engine, float* left, float* right, std::size_t frames,
                              const Preset& preset, const RackPlayback& playback) noexcept;

/// Render on an independent engine with the preset microphone or the supplied custom IR.
Wave renderOfflinePreset(Wave audio, const Preset& preset,
                         std::span<const float> impulse = {}, std::size_t tailFrames = 0, std::size_t blockSize = 128);
} // namespace cyfrin
