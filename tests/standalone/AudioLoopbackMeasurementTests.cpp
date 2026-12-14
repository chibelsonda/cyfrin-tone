#include "apps/standalone/AudioLoopbackMeasurement.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using cyfrin::AudioLoopbackMeasurement;
using Outcome = AudioLoopbackMeasurement::Outcome;
using State = AudioLoopbackMeasurement::State;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void checkStream(double rate, int delay)
{
    auto prepared = AudioLoopbackMeasurement::prepare(rate);
    expect(prepared.has_value(), "Supported device rate did not prepare");
    const auto frames = prepared->input.size();
    const auto expectedProbe = prepared->probe;
    const auto lead = prepared->leadFrames;
    AudioLoopbackMeasurement meter;
    meter.start(std::move(*prepared));
    const std::array blockSizes { 127, 384, 241, 512 };
    std::vector<float> sent(frames + 512);
    std::array<float, 512> input {}, idleOutput {};
    std::size_t position = 0;
    for (std::size_t block = 0; position < frames; ++block)
    {
        const auto length = blockSizes[block % blockSizes.size()];
        for (int i = 0; i < length; ++i)
        {
            const auto sample = static_cast<int>(position) + i;
            const auto received = sample >= delay ? sent[static_cast<std::size_t>(sample - delay)] : 0.0f;
            input[static_cast<std::size_t>(i)] = -0.4f * received + 0.025f
                + 0.0008f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 196.0 * sample / rate));
        }
        idleOutput.fill(1.0f);
        const float* const inputs[] { nullptr, input.data() };
        float* const outputs[] { nullptr, sent.data() + position, idleOutput.data() };
        expect(meter.process(inputs, 2, outputs, 3, length), "The active test failed to own its playback block");
        expect(std::all_of(idleOutput.begin(), idleOutput.begin() + length, [](float v) { return v == 0.0f; }),
               "The probe reached more than one output");
        position += static_cast<std::size_t>(length);
    }
    expect(std::equal(expectedProbe.begin(), expectedProbe.end(), sent.begin() + static_cast<std::ptrdiff_t>(lead)),
           "Probe timing changed across block boundaries");
    expect(meter.state() == State::captured, "The sample window did not finish");
    auto result = meter.takeCapture();
    expect(result.has_value() && !meter.takeCapture(), "Captured samples were not handed off exactly once");
    const auto reading = AudioLoopbackMeasurement::analyse(*result);
    expect(reading.outcome == Outcome::measured && reading.delayFrames == delay && reading.sampleRate == rate,
           "The measured latency did not match the delayed, inverted loopback with noise and DC");
    expect(!meter.process(nullptr, 0, nullptr, 0, 128), "The completed test still owned playback");
    meter.interrupt();
    expect(meter.state() == State::idle, "Device reopen did not invalidate the measured result");
}

void checkRejectedReturns()
{
    constexpr auto rate = 48000.0;
    auto capture = *AudioLoopbackMeasurement::prepare(rate);
    for (std::size_t i = 0; i < capture.input.size(); ++i)
        capture.input[i] = 0.02f + 0.009f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 1400.0 * i / rate));
    expect(AudioLoopbackMeasurement::analyse(capture).outcome == Outcome::noReturn,
           "Unrelated input produced a loopback reading");
    capture.input[27] = 1.0f;
    expect(AudioLoopbackMeasurement::analyse(capture).outcome == Outcome::clipped, "Clipped return was accepted");
    capture.input[27] = std::numeric_limits<float>::infinity();
    expect(AudioLoopbackMeasurement::analyse(capture).outcome == Outcome::invalid, "Non-finite return was accepted");

    std::ranges::fill(capture.input, 0.0f);
    for (std::size_t i = 0; i < capture.probe.size(); ++i)
    {
        capture.input[capture.leadFrames + 787 + i] += capture.probe[i] * 0.5f;
        capture.input[capture.leadFrames + 3911 + i] += capture.probe[i] * 0.5f;
    }
    expect(AudioLoopbackMeasurement::analyse(capture).outcome == Outcome::ambiguous,
           "Two comparable loopback paths gave a misleading measurement");

    AudioLoopbackMeasurement meter;
    meter.start(std::move(capture));
    expect(!meter.process(nullptr, 0, nullptr, 0, 512) && meter.state() == State::interrupted,
           "Missing channels did not interrupt the test");
    meter.start(*AudioLoopbackMeasurement::prepare(rate));
    meter.interrupt();
    expect(!meter.takeCapture() && !meter.process(nullptr, 0, nullptr, 0, 512), "Canceled test kept owning playback");
    expect(!AudioLoopbackMeasurement::prepare(0), "Stopped audio prepared a probe");
}
} // namespace

int main()
{
    try
    {
        checkStream(44100, 731);
        checkStream(48000, 1367);
        checkStream(96000, 2083);
        checkRejectedReturns();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
