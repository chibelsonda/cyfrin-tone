#include "apps/standalone/AudioPeakHold.h"

#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace
{
using cyfrin::AudioPeakHold;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void checkTransientHold(int sampleRate)
{
    AudioPeakHold meter;
    meter.setSampleRate(sampleRate);
    meter.setEnabled(true);
    const std::array first { 0.25f, -1.125f, 0.25f };
    const std::array second { 0.25f, 0.25f, AudioPeakHold::clipLevel };
    const float* const inputs[] { first.data(), nullptr, second.data() };
    meter.processInput(inputs, 3, static_cast<int>(first.size()));
    expect(meter.input().peak == 1.125f && meter.input().clipped, "Missed a one-sample input overload");

    const std::array left { 0.25f, 0.5f };
    const std::array right { -0.75f, -0.25f };
    const float* const outputs[] { left.data(), right.data() };
    meter.processOutput(outputs, 2, static_cast<int>(left.size()));
    expect(meter.output().peak == 0.75f && !meter.output().clipped, "Output peak used only one channel or inherited input clip");

    const auto frames = sampleRate * AudioPeakHold::holdSeconds;
    const std::vector<float> quiet(static_cast<std::size_t>(frames), 0.125f);
    const float* const tail[] { quiet.data() };
    meter.processInput(tail, 1, 127);
    meter.processInput(tail, 1, frames - 129);
    expect(meter.input().peak == 1.125f && meter.input().clipped, "Input peak expired before its hold time");
    meter.processInput(tail, 1, 1);
    expect(meter.input().peak == 0.125f && meter.input().clipped, "Later clip did not outlast the earlier peak");
    meter.processInput(tail, 1, 1);
    expect(!meter.input().clipped, "Clip warning did not expire after two seconds");
    expect(meter.output().peak == 0.75f, "Input advances affected the independent output hold");
}

void checkResetAndInvalidSamples()
{
    AudioPeakHold meter;
    meter.setSampleRate(48000);
    const std::array samples { std::numeric_limits<float>::quiet_NaN(), -1.0f,
                               std::numeric_limits<float>::infinity() };
    const float* const channels[] { nullptr, samples.data() };
    meter.processOutput(channels, 2, static_cast<int>(samples.size()));
    expect(meter.output().peak == 0.0f && !meter.output().clipped, "Measured while the settings panel was closed");
    meter.setEnabled(true);
    meter.processOutput(channels, 2, static_cast<int>(samples.size()));
    expect(meter.output().peak == 1.0f && meter.output().clipped, "Invalid samples hid the valid output overload");
    meter.processOutput(nullptr, 0, 512);
    expect(meter.output().peak == 0.0f && !meter.output().clipped, "Missing outputs kept a stale reading");

    meter.processInput(channels, 2, static_cast<int>(samples.size()));
    meter.setSampleRate(48000);
    expect(meter.input().peak == 0.0f && !meter.input().clipped, "Device reopen at the same rate kept a stale warning");
    meter.processInput(channels, 2, static_cast<int>(samples.size()));
    meter.setEnabled(false);
    expect(meter.input().peak == 0.0f && !meter.input().clipped, "Closing the panel kept a stale warning");
    meter.setEnabled(true);
    meter.setSampleRate(0.0);
    meter.processInput(channels, 2, static_cast<int>(samples.size()));
    expect(meter.input().peak == 0.0f && !meter.input().clipped, "Stopped device accepted a peak");
}
} // namespace

int main()
{
    try
    {
        checkTransientHold(44100);
        checkTransientHold(96000);
        checkResetAndInvalidSamples();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
