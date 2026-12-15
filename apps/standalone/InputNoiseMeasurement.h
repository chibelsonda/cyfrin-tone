#pragma once

namespace cyfrin
{
// The standalone holder serializes access with the device manager's audio callback lock.
/// Measures a bounded input noise window and publishes a result for the standalone diagnostics page.
class InputNoiseMeasurement final
{
public:
    /// Noise test lifecycle and terminal outcome.
    enum class State { idle, measuring, complete, interrupted, clipped, invalid };
    /// Published noise measurement and validity status.
    struct Reading
    {
        State state = State::idle;
        double rms = 0.0;
    };

    static constexpr int durationSeconds = 2;

    /// Calculate the measurement window at the device sample rate in Hz.
    void setSampleRate(double sampleRate) noexcept;
    /// Arm the next input noise measurement.
    void start() noexcept;
    /// Accumulate the active measurement from one mono device block on the audio callback.
    void process(const float* input, int frames) noexcept;
    /// Stop an incomplete measurement due to a device interruption.
    void interrupt() noexcept;
    /// Reset the measurement state.
    void cancel() noexcept;
    Reading reading() const noexcept { return result; }

private:
    /// Publish the completed measurement or failed state to the control side.
    void finish(State state) noexcept;

    Reading result;
    int totalFrames = 0, remaining = 0;
    double sum = 0.0, squares = 0.0;
};
} // namespace cyfrin
