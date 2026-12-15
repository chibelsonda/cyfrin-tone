#pragma once

#include "core/serialization/Wave.h"

#include <cstdint>
#include <optional>

namespace cyfrin
{
/// Source at the trainer's original timeline and preallocated mono return at the same rate and length.
struct NamReampTake
{
    Wave source, response;
};

/**
 * @brief Own the buffers for one standalone hardware reamp and route just the chosen device channels.
 * All calls are serialized by JUCE's device callback lock in the standalone wrapper. Only process()
 * runs per device block. The control side prepares the take and moves it out after capture.
 */
class NamReampTransport final
{
public:
    enum class State { idle, recording, complete, interrupted }; ///< In-memory capture lifecycle.

    /// Snapshot of progress and raw return sample peak. Frame counts use the trainer sample rate.
    struct Progress
    {
        State state = State::idle;
        std::size_t frames = 0, total = 0;
        float peak = 0.0f;
    };

    /// Arm prepared mono buffers at the selected callback channel indices and linear send gain in (0, 1].
    bool start(NamReampTake&& prepared, int inputIndex, int outputIndex, float sendGain) noexcept;
    /// Stop the send immediately and mark incomplete data as interrupted. Storage is reclaimed on the control thread.
    void interrupt() noexcept;
    /// Invalidate channel selections, including a selection made while a training file is being decoded.
    void deviceChanged() noexcept;
    std::uint64_t deviceRevision() const noexcept { return revision; }
    /// Copy the current frame counts and absolute return peak under the device callback lock.
    Progress progress() const noexcept;
    /// Release both buffers after completion or interruption outside the callback.
    std::optional<NamReampTake> takeFinished() noexcept;

    /**
     * @brief During capture, send one source channel and record one raw input, zeroing all other outputs.
     * @param inputs Borrowed input channel buffers in callback order.
     * @param inputCount Number of input channel pointers.
     * @param outputs Borrowed output channel buffers in callback order.
     * @param outputCount Number of output channel pointers.
     * @param frames Sample frames in this device block.
     * @return True if capture owns the output block, including a partial final block or failed channel lookup.
     * @note Does not allocate, release buffers or take any additional locks.
     */
    bool process(const float* const* inputs, int inputCount, float* const* outputs, int outputCount, int frames) noexcept;

private:
    std::optional<NamReampTake> take;
    std::uint64_t revision = 0;
    std::size_t position = 0;
    float gain = 0.0f, peak = 0.0f;
    int input = 0, output = 0;
    State state = State::idle;
};
} // namespace cyfrin
