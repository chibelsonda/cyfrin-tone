#pragma once

#include <cstddef>
#include <optional>
#include <vector>

namespace cyfrin
{
// The device manager's callback lock serializes the capture state. Prepare and analyse off the audio thread.
class AudioLoopbackMeasurement final
{
public:
    enum class State { idle, measuring, captured, finished, interrupted };
    enum class Outcome { measured, noReturn, ambiguous, clipped, invalid };

    struct Result
    {
        Outcome outcome = Outcome::invalid;
        int delayFrames = 0;
        double sampleRate = 0;
    };

    struct Capture
    {
        double sampleRate;
        std::size_t leadFrames;
        std::vector<float> probe, input;
    };

    static std::optional<Capture> prepare(double sampleRate);
    static Result analyse(const Capture& capture);

    void start(Capture capture) noexcept;
    void interrupt() noexcept;
    std::optional<Capture> takeCapture() noexcept;
    State state() const noexcept { return status; }
    bool active() const noexcept { return status == State::measuring || status == State::captured; }

    bool process(const float* const* inputs, int inputCount, float* const* outputs, int outputCount, int frames) noexcept;

private:
    std::optional<Capture> capture;
    std::size_t position = 0;
    State status = State::idle;
};
} // namespace cyfrin
