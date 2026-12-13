#include "apps/standalone/InputNoiseMeasurement.h"

#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}
} // namespace

void runInputNoiseMeasurementTests()
{
    using State = cyfrin::InputNoiseMeasurement::State;
    cyfrin::InputNoiseMeasurement noise;
    constexpr int rate = 48000;
    constexpr int window = rate * cyfrin::InputNoiseMeasurement::durationSeconds;
    constexpr float offset = 0.125f, amplitude = 0.002f;
    std::vector<float> samples(window + 1);
    for (int i = 0; i < window; ++i)
        samples[static_cast<std::size_t>(i)] = offset + (i % 2 == 0 ? amplitude : -amplitude);
    samples.back() = 1.0f;

    noise.start();
    expect(noise.reading().state == State::invalid, "Accepted a noise check before the device was prepared");
    noise.setSampleRate(rate);
    noise.start();
    noise.process(samples.data(), 1023);
    noise.process(samples.data() + 1023, window - 1024);
    expect(noise.reading().state == State::measuring, "The measurement ended before the full sample window");
    noise.process(samples.data() + window - 1, 2);
    auto reading = noise.reading();
    expect(reading.state == State::complete && std::abs(reading.rms - amplitude) < 1.0e-7,
           "Noise RMS included DC offset or samples past the end of the window");

    noise.setSampleRate(44100);
    expect(noise.reading().state == State::idle, "The reading remained valid after the device rate changed");
    noise.start();
    noise.process(samples.data(), 256);
    noise.setSampleRate(44100);
    expect(noise.reading().state == State::interrupted, "A measurement continued through a device restart");
    noise.start();
    const std::array<float, 1> clipped { -1.0f };
    noise.process(clipped.data(), 1);
    expect(noise.reading().state == State::clipped, "A clipped input produced an accepted measurement");

    noise.start();
    const std::array<float, 1> invalid { std::numeric_limits<float>::quiet_NaN() };
    noise.process(invalid.data(), 1);
    expect(noise.reading().state == State::invalid, "A non-finite input produced an accepted measurement");

    noise.start();
    noise.process(nullptr, 256);
    expect(noise.reading().state == State::interrupted, "A missing guitar input was treated as silence");

    noise.start();
    noise.process(samples.data(), 256);
    noise.cancel();
    noise.process(samples.data(), window);
    expect(noise.reading().state == State::idle, "A canceled measurement published a stale result");

    const std::vector<float> silent(44100 * cyfrin::InputNoiseMeasurement::durationSeconds, 0.0f);
    noise.start();
    noise.process(silent.data(), static_cast<int>(silent.size()));
    reading = noise.reading();
    expect(reading.state == State::complete && reading.rms == 0.0, "Digital silence did not produce a zero reading");
}
