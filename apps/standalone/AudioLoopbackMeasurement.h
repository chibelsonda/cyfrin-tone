#pragma once

#include <cstddef>
#include <optional>
#include <vector>

namespace cyfrin
{
// The device manager's callback lock serializes the capture state. Prepare and analyse off the audio thread.
/// Sends a known pulse and records its return for an offline estimate of round-trip latency.
class AudioLoopbackMeasurement final
{
public:
    /// Transport states for acquisition and offline measurement.
    enum class State { idle, measuring, captured, finished, interrupted };
    /// Classification of the analyzed return signal.
    enum class Outcome { measured, noReturn, ambiguous, clipped, invalid };

    /// Analysis outcome and measured loopback timing and signal quality.
    struct Result
    {
        Outcome outcome = Outcome::invalid;
        int delayFrames = 0;
        double sampleRate = 0;
    };

    /// Prepared probe and sample storage transferred between control and callback owners.
    struct Capture
    {
        double sampleRate;
        std::size_t leadFrames;
        std::vector<float> probe, input;
    };

    /// Allocate the source and capture buffers at the given rate in Hz before arming the measurement.
    static std::optional<Capture> prepare(double sampleRate);
    /// Find and validate the returned probe outside the audio callback.
    static Result analyse(const Capture& capture);

    /// Transfer the prepared capture into the loopback measurement.
    void start(Capture capture) noexcept;
    void interrupt() noexcept;
    /// Take ownership of finished measurement data when the callback has published it.
    std::optional<Capture> takeCapture() noexcept;
    State state() const noexcept { return status; }
    bool active() const noexcept { return status == State::measuring || status == State::captured; }

    /// Write the probe to device output and gather the selected device input while a loopback measurement is active.
    bool process(const float* const* inputs, int inputCount, float* const* outputs, int outputCount, int frames) noexcept;

private:
    std::optional<Capture> capture;
    std::size_t position = 0;
    State status = State::idle;
};
} // namespace cyfrin
