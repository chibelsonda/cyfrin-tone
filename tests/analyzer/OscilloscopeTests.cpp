#include "features/analyzer/Oscilloscope.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace
{
using namespace cyfrin;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void triggerAndTimebase()
{
    for (const auto rate : { 22050.0f, 48000.0f, 96000.0f, 192000.0f, 384000.0f })
    {
        const auto size = std::min(32768, static_cast<int>(rate * 0.17f));
        std::vector<float> left(static_cast<std::size_t>(size)), right(left.size());
        for (const auto offset : { 0.0, 0.48, 2.97 })
        {
            for (int i = 0; i < size; ++i)
            {
                const auto sine = static_cast<float>(std::sin(offset + 2.0 * std::numbers::pi * 110.0 * i / rate));
                left[static_cast<std::size_t>(i)] = 0.22f * sine;
                right[static_cast<std::size_t>(i)] = -0.7f * sine;
            }
            for (const auto duration : { 5.0f, 10.0f, 20.0f, 50.0f })
            {
                const auto window = scopeWindow(left, right, rate, duration);
                expect(window.trigger == ScopeWindow::Trigger::right && window.channels[0].size() == window.channels[1].size(),
                       "The scope ignored the stronger stereo channel or lost a channel");
                expect(std::abs(window.milliseconds - duration) < 0.03f && window.start >= 0.0f
                       && window.start + window.intervals < static_cast<float>(size),
                       "The selected oscilloscope timebase left the captured window");
                const auto triggerAt = window.start + window.triggerPosition * window.intervals;
                const auto crossing = scopeRange(window.channels[1], triggerAt, triggerAt);
                const auto before = scopeRange(window.channels[1], triggerAt - 1.0f, triggerAt - 1.0f);
                const auto after = scopeRange(window.channels[1], triggerAt + 1.0f, triggerAt + 1.0f);
                expect(std::abs(crossing.maximum) < 0.00015f && before.maximum < 0.0f && after.minimum > 0.0f,
                       "The scope trigger did not align the window to a rising zero crossing");
                const auto opposite = scopeRange(window.channels[0], triggerAt - 1.0f, triggerAt - 1.0f);
                expect(opposite.minimum > 0.0f, "The scope cancelled opposite-polarity stereo channels");
            }
        }
    }
}

void freeRunAndPeaks()
{
    constexpr float rate = 48000.0f;
    std::vector<float> samples(8192, 0.28f);
    const auto dc = scopeWindow(samples, {}, rate, 20.0f);
    expect(dc.trigger == ScopeWindow::Trigger::free && dc.channels[1].empty()
           && dc.start + dc.intervals == 8191.0f, "A DC or mono signal produced a false trigger");
    std::ranges::fill(samples, 0.0f);
    samples[8188] = std::numeric_limits<float>::infinity();
    samples[8189] = std::numeric_limits<float>::quiet_NaN();
    const auto silence = scopeWindow(samples, {}, rate, 20.0f);
    const auto extent = scopeRange(silence.channels[0], silence.start, silence.start + silence.intervals);
    expect(silence.trigger == ScopeWindow::Trigger::free && extent.minimum == 0.0f && extent.maximum == 0.0f,
           "Silence or nonfinite input produced a false peak or trigger");

    constexpr std::array<float, 6> transient { 0.0f, 0.0f, 0.85f, -0.55f, 0.0f, 0.0f };
    const auto peaks = scopeRange(transient, 0.65f, 4.30f);
    expect(peaks.minimum == -0.55f && peaks.maximum == 0.85f, "The scope removed short peaks when downsampling the trace");
    const auto betweenSamples = scopeRange(transient, 1.5f, 1.5f);
    expect(betweenSamples.maximum == 0.425f && betweenSamples.minimum == betweenSamples.maximum,
           "The scope failed to interpolate between samples at close zoom");
}
} // namespace

void runOscilloscopeTests()
{
    triggerAndTimebase();
    freeRunAndPeaks();
}
