#include "TestSuites.h"
#include "TestSupport.h"
#include "features/effects/pitch/ExpressionPitch.h"

#include <cmath>
#include <numbers>

namespace cyfrin::test
{
namespace
{
constexpr double sourcePitch = 293.665;

float inputTone(double sample, double rate)
{
    return static_cast<float>(0.18 * std::sin(2.0 * std::numbers::pi * sourcePitch * sample / rate));
}

void sweepEndpoints(double rate)
{
    auto values = defaults();
    values[index(Param::expressionPitchHeel)] = -24;
    values[index(Param::expressionPitchToe)] = 24;
    ExpressionPitch pedal;
    pedal.prepare(rate);
    for (const auto position : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f })
    {
        values[index(Param::expressionPitchPosition)] = position;
        pedal.configure(values, false);
        const auto expected = sourcePitch * std::exp2((-24.0 + 0.48 * position) / 12.0);
        const auto cycles = static_cast<int>(rate * 0.30);
        double first = -1.0, last = -1.0, energy = 0.0;
        float previous = 0.0f;
        int crossings = 0;
        for (int sample = 0; sample < cycles; ++sample)
        {
            const auto input = inputTone(sample, rate);
            const auto output = pedal.process({ input, -0.5f * input });
            expect(std::abs(output[1] + 0.5f * output[0]) < 1.0e-6f, "Expression pitch changed the stereo image");
            if (sample > cycles / 2)
            {
                energy += output[0] * output[0];
                if (previous <= 0 && output[0] > 0)
                {
                    last = sample - 1 - previous / static_cast<double>(output[0] - previous);
                    if (crossings++ == 0)
                        first = last;
                }
                if (position == 50.0f)
                    expect(output[0] == input, "Neutral pitch did not return to exact dry output");
            }
            previous = output[0];
        }
        expect(crossings > 2 && energy > 0.005 * cycles, "Expression pitch lost the wet voice");
        expect(std::abs(rate * (crossings - 1) / (last - first) - expected) < 0.02 * expected,
               "The treadle did not interpolate the heel and toe pitches in semitones");
    }
}

void reversedTravel(double rate)
{
    ExpressionPitch pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::expressionPitchHeel)] = 24;
    values[index(Param::expressionPitchToe)] = -24;
    values[index(Param::expressionPitchPosition)] = 0;
    values[index(Param::expressionPitchMix)] = 0;
    pedal.configure(values, true);
    constexpr Stereo dry { -0.12f, 0.28f };
    expect(pedal.process(dry) == dry, "Mix at zero did not pass the dry input immediately");

    pedal.prepare(rate);
    values[index(Param::expressionPitchMix)] = 100;
    pedal.configure(values, true);
    const auto frames = static_cast<int>(rate / 2);
    const auto interval = frames / 20;
    float previous = 0.0f;
    for (int i = 0; i < frames; ++i)
    {
        if (i % interval == 0)
        {
            values[index(Param::expressionPitchPosition)] = std::min(100.0f, 5.0f * (i / interval));
            pedal.configure(values, false);
        }
        const auto output = pedal.process({ inputTone(i, rate), 0.0f });
        expect(std::isfinite(output[0]) && output[1] == 0.0f && std::abs(output[0] - previous) < 0.10f,
               "A reversed treadle sweep clicked or leaked into the silent channel");
        previous = output[0];
    }
}
} // namespace

void runExpressionPitchTests()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        sweepEndpoints(rate);
        reversedTravel(rate);
    }
}
} // namespace cyfrin::test
