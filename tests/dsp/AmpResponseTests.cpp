#include "features/amplifiers/CircuitAmplifier.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using namespace cyfrin;
constexpr auto turn = 2.0 * std::numbers::pi;
constexpr auto duration = 0.75;

struct ResponseTest
{
    AmpModel model;
    unsigned rate;

    void expect(bool condition, std::string_view message) const
    {
        if (!condition)
            throw std::runtime_error(std::string(ampModelNames[index(model)]) + " at "
                                     + std::to_string(rate) + " Hz: " + std::string(message));
    }

    std::size_t frames(double seconds) const { return static_cast<std::size_t>(std::lround(seconds * rate)); }

    auto window(const std::vector<float>& output, double start, double end) const
    {
        return std::span(output).subspan(frames(start), frames(end) - frames(start));
    }

    template<typename Input>
    std::vector<float> render(Input input) const
    {
        CircuitAmplifier amp;
        amp.prepare(rate);
        auto values = defaults();
        values[index(Param::ampModel)] = static_cast<float>(index(model));
        values[index(Param::ampGain)] = 68.0f;
        values[index(Param::ampMaster)] = -9.0f;
        amp.configure(values, true);

        std::vector<float> output(frames(duration));
        for (std::size_t i = 0; i < output.size() + OversampledWaveshaper::latency; ++i)
        {
            const auto sample = amp.process({ static_cast<float>(input(static_cast<double>(i) / rate)), 0.0f });
            expect(std::abs(sample[0]) < 1.0f, "output clipped or became nonfinite");
            expect(sample[1] == 0.0f, "left channel leaked to the right");
            if (i >= OversampledWaveshaper::latency)
                output[i - OversampledWaveshaper::latency] = sample[0];
        }
        return output;
    }

    template<typename Phase>
    double component(std::span<const float> samples, double start, Phase phase) const
    {
        double real = 0.0, imaginary = 0.0, weight = 0.0;
        for (std::size_t i = 0; i < samples.size(); ++i)
        {
            const auto angle = phase(start + static_cast<double>(i) / rate);
            const auto taper = 0.5 - 0.5 * std::cos(turn * static_cast<double>(i) / static_cast<double>(samples.size()));
            real += samples[i] * taper * std::cos(angle);
            imaginary += samples[i] * taper * std::sin(angle);
            weight += taper;
        }
        return 2.0 * std::hypot(real, imaginary) / weight;
    }

    double tone(std::span<const float> samples, double frequency) const
    {
        return component(samples, 0, [frequency](double time) { return turn * frequency * time; });
    }
};

double rms(std::span<const float> samples)
{
    double square = 0;
    for (const auto sample : samples)
        square += static_cast<double>(sample) * sample;
    return std::sqrt(square / static_cast<double>(samples.size()));
}

void playingDynamics(const ResponseTest& test)
{
    const auto rollOff = test.render([](double time)
    {
        const auto gain = std::lerp(0.17, 0.006, std::clamp((time - 0.18) / 0.34, 0.0, 1.0));
        return gain * std::sin(turn * 220.0 * time);
    });
    const auto strong = test.window(rollOff, 0.06, 0.16);
    const auto middle = test.window(rollOff, 0.37, 0.45);
    const auto soft = test.window(rollOff, 0.57, 0.72);
    test.expect(rms(strong) > rms(middle) * 1.05 && rms(middle) > rms(soft) * 1.8,
                "reducing the input level did not progressively reduce output");
    const auto distortion = [&test](std::span<const float> samples)
    {
        return std::hypot(test.tone(samples, 440.0), test.tone(samples, 660.0)) / test.tone(samples, 220.0);
    };
    test.expect(distortion(strong) > distortion(soft) * 1.5, "rolling off input volume did not reduce distortion");

    const auto pluck = [&test](double decay)
    {
        return test.render([decay](double time)
        {
            const auto phase = turn * 82.4 * time;
            const auto attack = std::min(time / 0.004, 1.0);
            return 0.16 * attack * std::exp(-time / decay) * (std::sin(phase) + 0.35 * std::sin(2.0 * phase));
        });
    };
    const auto muted = pluck(0.048);
    const auto sustained = pluck(0.49);
    const auto attack = rms(test.window(muted, 0.012, 0.047));
    const auto tail = rms(test.window(muted, 0.34, 0.46));
    test.expect(attack > 0.003 && tail < attack * 0.06, "a short muted note lost its attack or left a prolonged tail");
    test.expect(rms(test.window(sustained, 0.52, 0.70)) > attack * 0.22, "an open note lost its sustain");
}

void pitchAndVoicing(const ResponseTest& test)
{
    constexpr std::array chord { 110.0, 138.59, 164.81 };
    const auto played = test.render([chord](double time)
    {
        double value = 0.0;
        for (const auto note : chord)
            value += std::sin(turn * note * time);
        return 0.035 * value;
    });
    const auto held = test.window(played, 0.15, 0.70);
    for (const auto note : chord)
        test.expect(test.tone(held, note) > 0.30 * rms(held), "a note disappeared from the chord");

    // A matched fundamental with two different input spectra checks response to pickup voicing.
    const auto pickupSpectrum = [&test](double overtone)
    {
        return test.render([overtone](double time)
        {
            const auto phase = turn * 330.0 * time;
            return 0.005 * (std::sin(phase) + overtone * std::sin(3.0 * phase));
        });
    };
    const auto dark = pickupSpectrum(0.06);
    const auto bright = pickupSpectrum(0.42);
    const auto darkNote = test.window(dark, 0.15, 0.70);
    const auto brightNote = test.window(bright, 0.15, 0.70);
    test.expect(test.tone(brightNote, 990.0) / test.tone(brightNote, 330.0)
                > 3.0 * test.tone(darkNote, 990.0) / test.tone(darkNote, 330.0),
                "a change in pickup-like spectral balance was lost");

    const auto bend = [](double time)
    {
        const auto ramp = std::clamp(time - 0.20, 0.0, 0.20);
        return turn * (330.0 * time + 100.0 * ramp * ramp + 40.0 * std::max(time - 0.40, 0.0));
    };
    const auto bent = test.render([bend](double time) { return 0.07 * std::sin(bend(time)); });
    const auto before = test.window(bent, 0.07, 0.19);
    const auto after = test.window(bent, 0.45, 0.71);
    test.expect(test.tone(before, 330.0) > test.tone(before, 370.0) * 8.0
                && test.tone(after, 370.0) > test.tone(after, 330.0) * 8.0,
                "a pitch bend lost its original or final pitch");

    const auto vibrato = [](double time) { return turn * 440.0 * time + 2.0 * (1.0 - std::cos(turn * 5.0 * time)); };
    const auto vibrating = test.render([vibrato](double time) { return 0.07 * std::sin(vibrato(time)); });
    const auto phrase = test.window(vibrating, 0.09, 0.71);
    test.expect(test.component(phrase, 0.09, vibrato) > 2.5 * test.tone(phrase, 440.0),
                "vibrato modulation was lost");
}

/// Verify all circuit and ratio combinations beyond the default-rate response suite.
void oversampledResponse(const ResponseTest& test)
{
    CircuitAmplifier amp;
    amp.prepare(test.rate);
    auto values = defaults();
    values[index(Param::ampModel)] = static_cast<float>(index(test.model));
    values[index(Param::ampGain)] = 85.0f;
    values[index(Param::ampMaster)] = -6.0f;
    std::array<float, oversamplingChoices.size()> impulsePeaks {};
    for (std::size_t mode = 0; mode < impulsePeaks.size(); ++mode)
    {
        values[index(Param::ampOversampling)] = static_cast<float>(mode);
        amp.configure(values, true);
        std::size_t peakFrame = 0;
        for (std::size_t frame = 0; frame < 48; ++frame)
        {
            const auto sample = amp.process({ frame == 0 ? 0.1f : 0.0f, 0.0f });
            test.expect(std::abs(sample[0]) < 1.0f && sample[1] == 0.0f, "invalid oversampled impulse or channel leakage");
            if (std::abs(sample[0]) > impulsePeaks[mode])
            {
                impulsePeaks[mode] = std::abs(sample[0]);
                peakFrame = frame;
            }
        }
        test.expect(impulsePeaks[mode] > 0.01f, "oversampling muted the circuit");
        // Vesper has a broadband impulse peak. Other voicings can peak later because of their tone filters.
        if (test.model == AmpModel::vesper)
            test.expect(peakFrame == OversampledWaveshaper::latency, "oversampling moved Vesper's impulse peak");
    }
    test.expect(impulsePeaks.front() != impulsePeaks.back(), "the circuit ignored its oversampling choice");
}

/// Change the circuit and ratio together, then choose a third ratio before the first fade settles.
void oversamplingTransitions(unsigned rate)
{
    const ResponseTest test { AmpModel::vesper, rate };
    CircuitAmplifier switching, previous, destination;
    for (auto* amp : { &switching, &previous, &destination })
        amp->prepare(rate);

    auto values = defaults();
    switching.configure(values, true);
    previous.configure(values, true);
    values[index(Param::ampModel)] = static_cast<float>(index(AmpModel::ironwake));
    values[index(Param::ampOversampling)] = 2.0f;
    destination.configure(values, true);

    const auto firstChange = rate / 10;
    const auto secondChange = firstChange + rate / 400;
    for (unsigned frame = 0; frame < rate / 2; ++frame)
    {
        if (frame == firstChange || frame == secondChange)
        {
            values[index(Param::ampOversampling)] = frame == firstChange ? 0.0f : 2.0f;
            switching.configure(values, false);
        }
        const Stereo input { 0.15f * static_cast<float>(std::sin(turn * 220.0 * frame / rate)), 0.0f };
        const auto actual = switching.process(input);
        const auto outgoing = previous.process(input);
        const auto incoming = destination.process(input);
        test.expect(std::abs(actual[0]) < 1.0f && actual[1] == 0.0f, "oversampling transition produced invalid stereo audio");
        if (frame == firstChange)
            test.expect(std::abs(actual[0] - outgoing[0]) < 0.002f, "the outgoing circuit was replaced abruptly");
        if (frame > 2 * rate / 5)
            test.expect(std::abs(actual[0] - incoming[0]) < 0.0001f, "oversampling did not settle on the last circuit and ratio");
    }
}

/// Verify Redvale's channel controls, Normal breakup and standby at the circuit entry point.
void redvaleChannelControls()
{
    constexpr unsigned rate = 48000;
    auto settings = defaults();
    settings[index(Param::ampModel)] = static_cast<float>(index(AmpModel::redvale));
    const auto level = [](const Values& values, float frequency, float peak = 0.04f)
    {
        CircuitAmplifier amp;
        amp.prepare(rate);
        amp.configure(values, true);
        double energy = 0.0;
        for (unsigned i = 0; i < rate / 5; ++i)
        {
            const auto sample = peak * static_cast<float>(std::sin(turn * frequency * i / rate));
            const auto output = amp.process({ sample, 0.0f })[0];
            if (i >= rate / 10)
                energy += static_cast<double>(output) * output;
        }
        return std::sqrt(energy * 10.0 / rate);
    };
    const ResponseTest test { AmpModel::redvale, rate };
    const auto overdrive = level(settings, 440.0f);
    settings[index(Param::redvaleNormalMaster)] = -12.0f;
    test.expect(level(settings, 440.0f) == overdrive, "Normal master changed the Overdrive channel");
    settings[index(Param::redvaleOverdrive)] = 0.0f;
    const auto clean = level(settings, 440.0f);
    settings[index(Param::ampMaster)] = 3.0f;
    test.expect(level(settings, 440.0f) == clean, "Overdrive master changed the Normal channel");
    settings[index(Param::redvaleNormalMaster)] = 0.0f;
    const auto normal = level(settings, 440.0f);
    test.expect(normal > 3.5 * clean, "Normal master did not set Normal output level");
    const auto cleanSoft = level(settings, 220.0f, 0.004f);
    const auto cleanHard = level(settings, 220.0f);
    settings[index(Param::redvaleCrunch)] = 1.0f;
    test.expect(level(settings, 440.0f) > 1.4 * normal, "Crunch did not drive the Normal channel");
    const auto crunchSoft = level(settings, 220.0f, 0.004f);
    const auto crunchHard = level(settings, 220.0f);
    test.expect(cleanHard > 8.5 * cleanSoft && crunchHard < 7.0 * crunchSoft,
                "Normal Clean and Crunch did not break up at different input levels");
    const auto dark = level(settings, 4200.0f);
    settings[index(Param::redvaleBright)] = 1.0f;
    test.expect(level(settings, 4200.0f) > 1.1 * dark, "Bright did not lift the Normal channel's upper range");
    settings[index(Param::redvaleStandby)] = 1.0f;
    test.expect(level(settings, 440.0f) == 0.0, "Standby did not mute the amplifier");
}
} // namespace

int main()
{
    try
    {
        redvaleChannelControls();
        for (std::size_t i = 0; i < ampModelNames.size(); ++i)
        {
            for (const auto rate : { 44100u, 48000u, 96000u })
            {
                const ResponseTest test { static_cast<AmpModel>(i), rate };
                playingDynamics(test);
                pitchAndVoicing(test);
            }
            for (const auto rate : { 48000u, 192000u })
                oversampledResponse({ static_cast<AmpModel>(i), rate });
            std::cout << ampModelNames[i] << " passed response and oversampling checks\n";
        }
        oversamplingTransitions(48000);
        oversamplingTransitions(192000);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
