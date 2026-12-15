#include "TestSuites.h"
#include "TestSupport.h"
#include "features/neural-modeling/NamRateConverter.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace cyfrin::test
{
namespace
{
/// Use identity inference so the output isolates the two rate-conversion filters.
Stereo roundTrip(NamRateConverter& converter, float input) noexcept
{
    converter.pushInput({ input, 0.0f });
    while (const auto frame = converter.nextCaptureFrame())
        converter.pushCaptureOutput(*frame);
    return converter.output();
}

void testDelay(double host, double capture)
{
    NamRateConverter converter(host, capture);
    std::vector<float> output(4096);
    constexpr std::size_t impulse = 1024;
    for (std::size_t i = 0; i < output.size(); ++i)
    {
        const auto frame = roundTrip(converter, i == impulse ? 1.0f : 0.0f);
        expect(frame[1] == 0.0f, "NAM converter mixed the left channel into the right");
        output[i] = frame.front();
    }
    const auto peak = static_cast<std::size_t>(std::ranges::max_element(output) - output.begin());
    expect(peak == impulse + converter.latency(), "NAM converter impulse peak disagreed with its integer latency");
}

double sineError(double host, double capture, double frequency, bool stopband)
{
    NamRateConverter converter(host, capture);
    constexpr int settling = 1024, testLength = 19000;
    const auto step = 2.0 * std::numbers::pi * frequency / host;
    double sum = 0.0;
    for (int frame = 0; frame < settling + testLength; ++frame)
    {
        const auto actual = roundTrip(converter, static_cast<float>(std::sin(step * frame)))[0];
        if (frame < settling)
            continue;
        const auto expected = stopband ? 0.0 : std::sin(step * (frame - static_cast<double>(converter.latency())));
        const auto error = actual - expected;
        sum += error * error;
    }
    return std::sqrt(sum / testLength);
}

/// Place a tone above the host Nyquist limit directly on the capture clock to isolate output filtering.
double outputAliasRms()
{
    constexpr double captureRate = 96000.0, hostRate = 44100.0, frequency = 30000.0;
    NamRateConverter converter(hostRate, captureRate);
    constexpr int settling = 1024, testLength = 19000;
    const auto step = 2.0 * std::numbers::pi * frequency / captureRate;
    int captureFrame = 0;
    double energy = 0.0;
    for (int frame = 0; frame < settling + testLength; ++frame)
    {
        converter.pushInput({});
        while (converter.nextCaptureFrame())
            converter.pushCaptureOutput({ static_cast<float>(std::sin(step * captureFrame++)), 0.0f });
        const auto output = converter.output()[0];
        if (frame >= settling)
            energy += output * output;
    }
    return std::sqrt(energy / testLength);
}
} // namespace

/// Check the streaming rate adapter for matching frame timing, delay, and reconstructed signal quality.
void runNamRateConversionTests()
{
    testDelay(44100, 48000);
    testDelay(96000, 48000);
    testDelay(192000, 22050);
    testDelay(22050, 192000);
    expect(sineError(44100, 48000, 6000.0, false) < 0.002, "44.1 kHz conversion changed passband gain or phase");
    expect(sineError(96000, 44100, 7000.0, false) < 0.002, "96 kHz conversion changed passband gain or phase");
    expect(sineError(192000, 22050, 18000.0, true) < 0.001, "Input conversion aliased content above the capture Nyquist");
    expect(outputAliasRms() < 0.001, "Output conversion aliased harmonics above the host Nyquist");
}
} // namespace cyfrin::test
