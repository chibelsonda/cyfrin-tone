#include "TestSuites.h"
#include "TestSupport.h"
#include "features/effects/delay/DigitalDelay.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace cyfrin::test
{
namespace
{
void timingAndChannelIsolation()
{
    DigitalDelay delay;
    delay.prepare(48000.0);
    auto values = defaults();
    values[index(Param::digitalDelayTime)] = 100;
    values[index(Param::digitalDelayFeedback)] = 0;
    values[index(Param::digitalDelayMix)] = 100;
    const auto checkTap = [&](int onset, double bpm)
    {
        delay.reset();
        delay.configure(values, bpm, true);
        for (int frame = 0; frame <= onset + 16; ++frame)
        {
            const auto echo = delay.process({ frame == 0 ? 0.5f : 0.0f, frame == 13 ? -0.25f : 0.0f });
            const auto left = frame == onset ? 0.5f : 0.0f;
            const auto right = frame == onset + 13 ? -0.25f : 0.0f;
            expect(std::abs(echo[0] - left) < 0.001f && std::abs(echo[1] - right) < 0.001f,
                   "Digital delay mistimed, filtered, or crossfed the first repeat");
        }
    };
    checkTap(4800, 120.0);
    values[index(Param::digitalDelaySync)] = 1;
    constexpr std::array subdivisions { 24000, 12000, 18000, 8000 };
    for (std::size_t i = 0; i < subdivisions.size(); ++i)
    {
        values[index(Param::digitalDelayDivision)] = static_cast<float>(i);
        checkTap(subdivisions[i], 120.0);
    }
    values[index(Param::digitalDelayDivision)] = 0;
    checkTap(96000, 30.0);
}

void feedbackDampingAndModulation()
{
    DigitalDelay delay;
    delay.prepare(48000.0);
    auto values = defaults();
    values[index(Param::digitalDelayTime)] = 20;
    values[index(Param::digitalDelayMix)] = 100;
    values[index(Param::digitalDelayFeedback)] = 70;
    const auto repeats = [&](float damping)
    {
        delay.reset();
        values[index(Param::digitalDelayDamping)] = damping;
        delay.configure(values, 120, true);
        std::array<float, 3> peaks {};
        for (int i = 0; i <= 2880; ++i)
        {
            const auto echo = delay.process({ i == 0 ? 0.5f : 0.0f, 0.0f });
            expect(echo[1] == 0.0f, "Digital delay feedback leaked between channels");
            if (i != 0 && i % 960 == 0)
                peaks[static_cast<std::size_t>(i / 960 - 1)] = echo[0];
        }
        return peaks;
    };
    const auto bright = repeats(18000);
    const auto dark = repeats(1500);
    expect(bright[0] == 0.5f && dark[0] == 0.5f && dark[1] > 0 && dark[1] < 0.30f * bright[1]
           && bright[2] < bright[1] && dark[2] < dark[1],
           "The High cut did not act solely on regenerating repeats");

    delay.prepare(48000.0);
    values[index(Param::digitalDelayFeedback)] = 0;
    values[index(Param::digitalDelayModulation)] = 100;
    delay.configure(values, 120, true);
    std::array<float, 1200> left {}, right {};
    for (std::size_t frame = 0; frame < left.size(); ++frame)
    {
        const auto echo = delay.process(frame == 0 ? Stereo { 0.5f, 0.5f } : Stereo {});
        left[frame] = echo[0];
        right[frame] = echo[1];
    }
    const auto early = std::ranges::max_element(left);
    const auto late = std::ranges::max_element(right);
    expect(*early > 0.25f && *late > 0.25f && early < left.begin() + 900 && late > right.begin() + 1020,
           "Digital delay modulation did not displace the two taps in opposite directions");
}

void timeAutomation()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        DigitalDelay delay;
        delay.prepare(rate);
        auto values = defaults();
        values[index(Param::digitalDelayTime)] = 20;
        values[index(Param::digitalDelayFeedback)] = 78;
        values[index(Param::digitalDelayModulation)] = 100;
        values[index(Param::digitalDelayMix)] = 60;
        delay.configure(values, 120, true);
        const auto duration = static_cast<int>(rate / 4.0);
        float previous = 0.0f;
        for (int frame = 0; frame < 3 * duration; ++frame)
        {
            if (frame % (duration / 4) == 0 && frame < duration)
            {
                values[index(Param::digitalDelayTime)] =
                    values[index(Param::digitalDelayTime)] == 20.0f ? 55.0f : 20.0f;
                delay.configure(values, 120, false);
            }
            const auto signal = frame < duration
                ? static_cast<float>(0.14 * std::sin(2.0 * std::numbers::pi * 337.0 * frame / rate)) : 0.0f;
            const auto echo = delay.process({ signal, 0.0f });
            expect(std::isfinite(echo[0]) && std::abs(echo[0]) < 0.8f && echo[1] == 0.0f,
                   "Digital delay became unstable during automation at maximum feedback");
            if (frame != duration)
                expect(std::abs(echo[0] - previous) < 0.12f, "Changing digital delay time caused a discontinuity");
            previous = echo[0];
        }
        expect(std::abs(previous) < 0.025f, "Digital delay feedback did not decay after the input stopped");
    }
}
} // namespace

void runDigitalDelayTests()
{
    timingAndChannelIsolation();
    feedbackDampingAndModulation();
    timeAutomation();
}
} // namespace cyfrin::test
