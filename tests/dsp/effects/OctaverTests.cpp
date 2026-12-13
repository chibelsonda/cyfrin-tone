#include "TestSuites.h"
#include "TestSupport.h"
#include "features/effects/pitch/Octaver.h"

#include <cmath>
#include <complex>
#include <numbers>
#include <span>
#include <vector>

namespace cyfrin::test
{
namespace
{
float guitarLikeTone(double phase)
{
    return static_cast<float>(0.15 * std::sin(phase) + 0.20 * std::sin(2.0 * phase + 0.4)
                              + 0.045 * std::sin(3.0 * phase));
}

double amplitudeAt(std::span<const Stereo> samples, std::size_t channel, double rate, double frequency)
{
    std::complex<double> sum {};
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const auto phase = 2.0 * std::numbers::pi * static_cast<double>(i) / rate;
        const auto weight = 0.5 - 0.5 * std::cos(phase * rate / static_cast<double>(samples.size()));
        sum += static_cast<double>(samples[i][channel]) * weight * std::polar(1.0, -phase * frequency);
    }
    return 4.0 * std::abs(sum) / static_cast<double>(samples.size());
}

void twoVoicesAndChannelIsolation()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        Octaver effect;
        effect.prepare(rate);
        auto values = defaults();
        values[index(Param::octaverDry)] = 0;
        values[index(Param::octaverOctave)] = values[index(Param::octaverSub)] = 100;
        values[index(Param::octaverTone)] = 0;
        effect.configure(values, true);

        constexpr double leftNote = 82.4069, rightNote = 146.8324;
        const auto count = static_cast<std::size_t>(rate * 0.60);
        std::vector<Stereo> output(count);
        for (std::size_t i = 0; i < output.size(); ++i)
        {
            const auto phase = 2 * std::numbers::pi * static_cast<double>(i) / rate;
            output[i] = effect.process({ guitarLikeTone(phase * leftNote), guitarLikeTone(phase * rightNote) });
        }
        const auto steady = std::span(output).last(count / 2);
        expect(amplitudeAt(steady, 0, rate, leftNote * 0.5) > 0.12
               && amplitudeAt(steady, 0, rate, leftNote * 0.25) > 0.12
               && amplitudeAt(steady, 1, rate, rightNote * 0.5) > 0.12
               && amplitudeAt(steady, 1, rate, rightNote * 0.25) > 0.12,
               "The octaver did not track both down-octave voices through strong input harmonics");
        expect(amplitudeAt(steady, 0, rate, rightNote * 0.5) < 0.02
               && amplitudeAt(steady, 1, rate, leftNote * 0.25) < 0.02,
               "The octaver leaked a pitch estimate into the other channel");

        values[index(Param::octaverDry)] = 100;
        values[index(Param::octaverOctave)] = values[index(Param::octaverSub)] = 0;
        effect.configure(values, true);
        constexpr Stereo dry { -0.17f, 0.24f };
        expect(effect.process(dry) == dry, "The dry octaver path changed the sample or added latency");
    }
}

void rangeAndNoteChanges()
{
    constexpr double rate = 48000;
    Octaver effect;
    effect.prepare(rate);
    auto values = defaults();
    values[index(Param::octaverDry)] = values[index(Param::octaverTone)] = 0;
    values[index(Param::octaverOctave)] = 100;
    effect.configure(values, true);
    double phase = 0;
    for (const auto note : { 41.2034, 1760.0 / 3.0, 110.0, 880.0 })
    {
        constexpr int duration = 18000;
        float previous = 0;
        int first = -1, last = -1, crossings = 0;
        for (int frame = 0; frame < duration; ++frame)
        {
            phase = std::remainder(phase + 2 * std::numbers::pi * note / rate, 2 * std::numbers::pi);
            const auto out = effect.process({ 0.21f * static_cast<float>(std::sin(phase)), 0.0f });
            expect(std::isfinite(out[0]) && out[1] == 0 && (frame == 0 || std::abs(out[0] - previous) < 0.075f),
                   "Monophonic note tracking introduced clicks or channel leakage");
            if (frame >= 3600 && previous <= 0 && out[0] > 0)
            {
                if (first < 0)
                    first = frame;
                last = frame;
                ++crossings;
            }
            previous = out[0];
        }
        expect(crossings > 1, "The octaver did not acquire the new note");
        const auto measured = rate * (crossings - 1) / (last - first);
        expect(std::abs(measured - 0.5 * note) < 0.015 * (note * 0.5),
               "The octaver did not settle within 1.5% of the expected pitch after a note change");
    }
    Stereo silence {};
    for (int frame = 0; frame < 12000; ++frame)
        silence = effect.process({});
    expect(std::abs(silence[0]) < 0.0005f && silence[1] == 0, "The octave voices did not clear after silence");
}

void toneChangesHarmonics()
{
    constexpr double rate = 48000, frequency = 196;
    Octaver effect;
    auto values = defaults();
    values[index(Param::octaverDry)] = 0;
    values[index(Param::octaverOctave)] = 100;
    const auto render = [&](float tone)
    {
        effect.prepare(rate);
        values[index(Param::octaverTone)] = tone;
        effect.configure(values, true);
        std::vector<Stereo> output(24000);
        for (std::size_t frame = 0; frame < output.size(); ++frame)
        {
            const auto phase = 2 * std::numbers::pi * frequency * static_cast<double>(frame) / rate;
            output[frame] = effect.process({ 0.24f * static_cast<float>(std::sin(phase)), 0.0f });
        }
        const auto tail = std::span(output).last(12000);
        return std::array { amplitudeAt(tail, 0, rate, frequency * 0.5), amplitudeAt(tail, 0, rate, frequency * 1.5) };
    };
    const auto mellow = render(0), bright = render(100);
    expect(mellow[0] > 0.1 && std::abs(mellow[0] - bright[0]) < 0.012 && bright[1] > 0.04 && mellow[1] < 0.005,
           "Octaver Tone did not add upper harmonics while preserving the fundamental");
}
} // namespace

void runOctaverTests()
{
    twoVoicesAndChannelIsolation();
    rangeAndNoteChanges();
    toneChangesHarmonics();
}
} // namespace cyfrin::test
