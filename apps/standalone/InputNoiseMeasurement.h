#pragma once

namespace cyfrin
{
// The standalone holder serializes access with the device manager's audio callback lock.
class InputNoiseMeasurement final
{
public:
    enum class State { idle, measuring, complete, interrupted, clipped, invalid };
    struct Reading
    {
        State state = State::idle;
        double rms = 0.0;
    };

    static constexpr int durationSeconds = 2;

    void setSampleRate(double sampleRate) noexcept;
    void start() noexcept;
    void process(const float* input, int frames) noexcept;
    void interrupt() noexcept;
    void cancel() noexcept;
    Reading reading() const noexcept { return result; }

private:
    void finish(State state) noexcept;

    Reading result;
    int totalFrames = 0, remaining = 0;
    double sum = 0.0, squares = 0.0;
};
} // namespace cyfrin
