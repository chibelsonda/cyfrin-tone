#pragma once

namespace cyfrin
{
/**
 * @brief Measures the raw guitar input peak and signal swing over a fixed window.
 * The callback accumulates samples. Control-side reads and changes must hold
 * the device manager's audio callback lock to serialize access.
 */
class InputGainCalibration final
{
public:
    /// Measurement progress and terminal result categories.
    enum class State { idle, measuring, complete, interrupted, tooQuiet, tooHot, invalid };
    /// Measurement state and absolute peak in linear full-scale units.
    struct Reading
    {
        State state = State::idle;
        float peak = 0.0f;
    };

    static constexpr int durationSeconds = 4;
    static constexpr float targetPeakDb = -12.0f;

    /// Set the device sample rate in Hz and update the capture window.
    void setSampleRate(double sampleRate) noexcept;
    /// Begin a fresh gain measurement for subsequent input blocks.
    void start() noexcept;
    /**
     * @brief Consume the remaining part of the measurement window from one callback block.
     * @param input First enabled input before mute and rig gain. A null channel interrupts measurement.
     * @param frames Available samples in the block.
     */
    void process(const float* input, int frames) noexcept;
    /// Mark an active calibration as interrupted when the input becomes unavailable.
    void interrupt() noexcept;
    /// Clear the current measurement request.
    void cancel() noexcept;
    Reading reading() const noexcept { return result; }

private:
    Reading result;
    int totalFrames = 0, remaining = 0;
    float minSample = 0.0f, maxSample = 0.0f;
};
} // namespace cyfrin
