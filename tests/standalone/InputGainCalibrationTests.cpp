#include "apps/standalone/InputGainCalibration.h"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace
{
using Calibration = cyfrin::InputGainCalibration;
using State = Calibration::State;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void checkWindowAndDeviceChange(int sampleRate)
{
    Calibration calibration;
    const auto frames = sampleRate * Calibration::durationSeconds;
    std::vector<float> input(frames + 1, 0.0f);
    input[frames - 1] = -0.125f;
    input[frames] = 1.0f;

    calibration.setSampleRate(sampleRate);
    calibration.start();
    calibration.process(input.data(), 511);
    calibration.process(input.data() + 511, frames - 512);
    expect(calibration.reading().state == State::measuring, "Completed before the end of the playing window");
    calibration.process(input.data() + frames - 1, 2);
    const auto reading = calibration.reading();
    expect(reading.state == State::complete && reading.peak == 0.125f,
           "Missed a negative peak or included samples after the playing window");

    calibration.setSampleRate(sampleRate);
    expect(calibration.reading().state == State::idle, "A device reopen kept the previous input's calibration");
    calibration.start();
    calibration.process(input.data(), 511);
    calibration.setSampleRate(0.0);
    calibration.process(input.data(), frames);
    expect(calibration.reading().state == State::interrupted, "Measurement survived an input device stop");
    calibration.start();
    expect(calibration.reading().state == State::invalid, "Started calibration on a stopped device");
}

void checkInputValidation()
{
    Calibration calibration;
    constexpr int sampleRate = 44100;
    const auto frames = sampleRate * Calibration::durationSeconds;
    std::vector<float> input(frames, 0.0f);
    calibration.setSampleRate(sampleRate);
    const auto measure = [&]
    {
        calibration.start();
        calibration.process(input.data(), frames);
        return calibration.reading().state;
    };
    expect(measure() == State::tooQuiet, "Digital silence produced a trim measurement");
    input.assign(frames, 0.2f);
    expect(measure() == State::tooQuiet, "A steady DC offset counted as playing");
    input[frames / 2] = 0.9f;
    expect(measure() == State::tooHot, "A single near-rail peak produced a trim measurement");
    input[0] = std::numeric_limits<float>::quiet_NaN();
    expect(measure() == State::invalid, "An invalid sample produced a trim measurement");

    calibration.start();
    calibration.process(nullptr, frames);
    expect(calibration.reading().state == State::interrupted, "A missing input was measured as silence");
    calibration.start();
    calibration.cancel();
    calibration.process(input.data(), frames);
    expect(calibration.reading().state == State::idle, "A canceled measurement accepted new samples");
}
} // namespace

int main()
{
    try
    {
        checkWindowAndDeviceChange(44100);
        checkWindowAndDeviceChange(96000);
        checkInputValidation();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
