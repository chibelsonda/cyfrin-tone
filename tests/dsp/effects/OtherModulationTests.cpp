#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

namespace cyfrin::test
{
namespace
{
void tremoloDsp()
{
    using namespace cyfrin;
    constexpr auto sampleRate = 48000.0;
    constexpr float input = 0.6f;
    constexpr auto period = 12000; // 4 Hz at 48 kHz.
    auto values = defaults();
    values[index(Param::tremoloRate)] = 4;
    values[index(Param::tremoloDepth)] = 100;

    for (const auto& [shape, crest] : { std::pair { 0.0f, 0.5f + 0.5f * std::sqrt(0.5f) },
                                      std::pair { 50.0f, 0.75f }, std::pair { 100.0f, 1.0f } })
    {
        StereoTremolo inPhase, opposite;
        inPhase.prepare(sampleRate);
        opposite.prepare(sampleRate);
        values[index(Param::tremoloShape)] = shape;
        values[index(Param::tremoloWidth)] = 0;
        inPhase.configure(values, true);
        values[index(Param::tremoloWidth)] = 100;
        opposite.configure(values, true);

        for (auto i = 0; i <= period; ++i)
        {
            const auto centred = inPhase.process({ input, input });
            const auto spread = opposite.process({ input, input });
            expect(centred[0] == centred[1] && centred[0] >= 0 && centred[0] <= input,
                   "Centred tremolo changed stereo balance or boosted the source");
            expect(std::abs(spread[0] + spread[1] - input) < 2.0e-6f,
                   "Full tremolo Width did not keep opposite modulation phases");
            if (i == period / 8)
                expect(std::abs(centred[0] - input * crest) < 1.0e-5f,
                       "Tremolo Shape did not reach its expected envelope");
            if (i == period / 4 || i == 3 * period / 4 || i == period)
            {
                const auto target = i == period / 4 ? input : i == period ? input * 0.5f : 0.0f;
                expect(std::abs(centred[0] - target) < 1.0e-5f, "Tremolo rate or phase wrap was incorrect");
            }
        }
    }

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        StereoTremolo tremolo;
        tremolo.prepare(rate);
        values[index(Param::tremoloRate)] = 12;
        values[index(Param::tremoloDepth)] = 0;
        values[index(Param::tremoloShape)] = 0;
        tremolo.configure(values, true);
        expect(tremolo.process({ input, 0 }) == Stereo { input, 0 }, "Zero Depth changed the dry signal");

        values[index(Param::tremoloDepth)] = 100;
        values[index(Param::tremoloShape)] = 100;
        tremolo.configure(values, false);
        auto prior = input;
        for (auto frame = 0; frame < static_cast<int>(rate / 4); ++frame)
        {
            const auto output = tremolo.process({ input, 0 });
            expect(output[0] >= 0 && output[0] <= input && output[1] == 0 && std::abs(output[0] - prior) < 0.02f,
                   "Live tremolo automation clicked, boosted the signal, or leaked channels");
            prior = output[0];
        }
    }
}

void tremoloRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::tremolo) && routing.insert(Slot::tremolo2, Slot::tremolo)
           && routing.splitBefore(Slot::tremolo) && routing.moveToSection(Slot::tremolo2, ChainSection::branchB),
           "Tremolo instances could not be placed on separate branches");
    const auto chain = routing.audioChain();
    expect(chain.parallel == ParallelSection { 0, 1, 1 } &&
           SignalRouting::decodeRack(SignalRouting::encodeRack(chain.order)) == chain.order,
           "Saving the tremolo rig changed the branch layout or slot identities");

    auto original = defaults();
    original[index(Param::output)] = 0;
    original[index(Param::tremoloOn)] = 1;
    original[index(Param::tremoloDepth)] = 0;
    auto duplicate = original;
    duplicate[index(Param::tremoloDepth)] = 100;
    duplicate[index(Param::tremoloShape)] = 100;
    duplicate[index(Param::tremoloWidth)] = 100;

    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        original[index(Param::branchBlend)] = blend;
        std::array<float, Engine::latency + 1> left {}, right {};
        left[0] = right[0] = 0.5f;
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(original), chain.renderValues(duplicate, true),
                           chain.order, 120, false, chain.renderSection());
        expect(std::all_of(right.begin(), right.end() - 1, [](float sample) { return sample == 0; })
               && right.back() == 0.5f && left.back() == (blend == 0.0f ? 0.5f : 0.0f),
               "The tremolo copy affected the original Depth or changed the rack latency");
    }
}

void harmonicTremoloDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::harmonicTremoloRate)] = 0.1f;
    values[index(Param::harmonicTremoloDepth)] = 100;
    values[index(Param::harmonicTremoloWidth)] = 100;
    const auto bandEnergy = [&](double frequency, float crossover)
    {
        HarmonicTremolo effect;
        effect.prepare(48000);
        values[index(Param::harmonicTremoloCrossover)] = crossover;
        effect.configure(values, true);
        std::array<double, 2> energy {};
        for (auto frame = 0; frame < 4800; ++frame)
        {
            const auto input = static_cast<float>(0.2 * std::sin(2.0 * std::numbers::pi * frequency * frame / 48000.0));
            const auto output = effect.process({ input, input });
            expect(std::abs(output[0] + output[1] - input) < 1.0e-5f,
                   "The opposite harmonic tremolo phases did not recombine to the input");
            if (frame < 1200)
                continue;
            for (std::size_t channel = 0; channel < energy.size(); ++channel)
                energy[channel] += static_cast<double>(output[channel]) * output[channel];
        }
        return energy;
    };

    const auto bass = bandEnergy(100, 620);
    const auto treble = bandEnergy(3500, 620);
    const auto atCrossover = bandEnergy(620, 620);
    expect(bass[1] > 24 * bass[0] && treble[0] > 24 * treble[1],
           "Harmonic tremolo did not alternate between bass and treble bands");
    expect(atCrossover[0] > 0.98 * atCrossover[1] && atCrossover[0] < 1.02 * atCrossover[1],
           "Harmonic tremolo did not divide the signal evenly at its crossover frequency");
    const auto below = bandEnergy(600, 180);
    const auto above = bandEnergy(600, 1800);
    expect(below[0] > 8 * below[1] && above[1] > 8 * above[0],
           "The harmonic tremolo crossover control did not move the band split");

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        HarmonicTremolo effect;
        effect.prepare(rate);
        values[index(Param::harmonicTremoloRate)] = 12;
        values[index(Param::harmonicTremoloCrossover)] = 180;
        values[index(Param::harmonicTremoloDepth)] = 0;
        values[index(Param::harmonicTremoloWidth)] = 0;
        effect.configure(values, true);
        expect(effect.process({ 0.4f, -0.3f }) == Stereo { 0.4f, -0.3f }, "Zero harmonic tremolo Depth changed the signal");

        float previous = 0;
        const auto frames = static_cast<int>(rate * 0.1);
        for (auto frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2)
            {
                values[index(Param::harmonicTremoloCrossover)] = 1800;
                values[index(Param::harmonicTremoloDepth)] = 100;
                values[index(Param::harmonicTremoloWidth)] = 100;
                effect.configure(values, false);
            }
            const auto source = static_cast<float>(0.25 * std::sin(2.0 * std::numbers::pi * 300.0 * frame / rate));
            const auto output = effect.process({ source, 0 });
            expect(std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.06f && output[1] == 0,
                   "Automating the harmonic tremolo created a discontinuity or leaked across channels");
            previous = output[0];
        }
    }
}

void harmonicTremoloRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::harmonicTremolo) && routing.insert(Slot::harmonicTremolo2, Slot::harmonicTremolo)
           && routing.splitBefore(Slot::harmonicTremolo) && routing.moveToSection(Slot::harmonicTremolo2, ChainSection::branchB),
           "Harmonic tremolo instances could not be placed on separate branches");
    const auto chain = routing.audioChain();
    expect(chain.parallel == ParallelSection { 0, 1, 1 } &&
           SignalRouting::decodeRack(SignalRouting::encodeRack(chain.order)) == chain.order,
           "Saving the harmonic tremolo rig changed the branch layout or slot identities");

    auto original = defaults();
    original[index(Param::output)] = 0;
    original[index(Param::harmonicTremoloOn)] = 1;
    original[index(Param::harmonicTremoloDepth)] = 0;
    auto duplicate = original;
    duplicate[index(Param::harmonicTremoloDepth)] = 100;
    duplicate[index(Param::harmonicTremoloWidth)] = 100;

    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        original[index(Param::branchBlend)] = blend;
        std::array<float, 701> left, right;
        left.fill(0.5f);
        right.fill(0.5f);
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(original), chain.renderValues(duplicate, true),
                           chain.order, 120, false, chain.renderSection());
        expect(std::all_of(right.begin(), right.begin() + Engine::latency, [](float sample) { return sample == 0; }),
               "The harmonic tremolo changed reported rack latency");
        if (blend == 0)
            expect(left.back() == 0.5f && right.back() == 0.5f, "The harmonic tremolo copy affected the original Depth");
        else
            expect(left.back() < 0.05f && right.back() > 0.45f,
                   "The harmonic tremolo copy did not apply its own Depth and Width");
    }
}

void vibratoDsp()
{
    using namespace cyfrin;
    constexpr double sampleRate = 48000;
    constexpr double sourceFrequency = 400;
    constexpr double modulationRate = 5;
    auto values = defaults();
    values[index(Param::vibratoRate)] = static_cast<float>(modulationRate);
    values[index(Param::vibratoDepth)] = 100;
    values[index(Param::vibratoWidth)] = 0;
    StereoVibrato vibrato;
    vibrato.prepare(sampleRate);
    vibrato.configure(values, true);

    double previousCrossing = -1, lowestPitch = sourceFrequency, highestPitch = sourceFrequency;
    float previous = 0;
    for (auto frame = 0; frame < 20000; ++frame)
    {
        const auto source = static_cast<float>(0.3 * std::sin(2 * std::numbers::pi * sourceFrequency * frame / sampleRate));
        const auto output = vibrato.process({ source, source });
        expect(output[0] == output[1], "In-phase vibrato changed the stereo balance");
        if (frame > 500 && previous < 0 && output[0] >= 0)
        {
            const auto crossing = frame - 1.0 - previous / (output[0] - previous);
            if (previousCrossing >= 0)
            {
                const auto pitch = sampleRate / (crossing - previousCrossing);
                lowestPitch = std::min(lowestPitch, pitch);
                highestPitch = std::max(highestPitch, pitch);
            }
            previousCrossing = crossing;
        }
        previous = output[0];
    }
    // A sinusoidal 2.5 ms tap excursion at 5 Hz moves a 400 Hz source by about 31.4 Hz.
    expect(lowestPitch > 367 && lowestPitch < 370 && highestPitch > 430 && highestPitch < 433,
           "Vibrato did not shift pitch above and below the original frequency");

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        vibrato.prepare(rate);
        values[index(Param::vibratoRate)] = 0.1f;
        values[index(Param::vibratoDepth)] = 0;
        values[index(Param::vibratoWidth)] = 0;
        vibrato.configure(values, true);
        previous = 0;
        for (auto frame = 0; frame < static_cast<int>(rate / 8); ++frame)
        {
            if (frame == static_cast<int>(rate / 16))
            {
                values[index(Param::vibratoRate)] = 10;
                values[index(Param::vibratoDepth)] = 100;
                values[index(Param::vibratoWidth)] = 100;
                vibrato.configure(values, false);
            }
            const auto source = static_cast<float>(0.3 * std::sin(2 * std::numbers::pi * sourceFrequency * frame / rate));
            const auto output = vibrato.process({ source, 0 });
            expect(std::isfinite(output[0]) && std::abs(output[0]) < 0.32f && output[1] == 0
                   && std::abs(output[0] - previous) < 0.05f,
                   "Vibrato automation made a discontinuity or leaked across channels");
            previous = output[0];
        }
    }
}

void vibratoRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::vibrato) && routing.insert(Slot::vibrato2, Slot::vibrato)
           && routing.splitBefore(Slot::vibrato) && routing.moveToSection(Slot::vibrato2, ChainSection::branchB),
           "Vibrato instances could not be routed on separate branches");
    const auto chain = routing.audioChain();
    expect(chain.parallel == ParallelSection { 0, 1, 1 } &&
           SignalRouting::decodeRack(SignalRouting::encodeRack(chain.order)) == chain.order,
           "Vibrato rack state lost a slot or branch");

    auto main = defaults();
    main[index(Param::output)] = 0;
    main[index(Param::vibratoOn)] = 1;
    main[index(Param::vibratoRate)] = 0.1f;
    main[index(Param::vibratoDepth)] = 0;
    auto copy = main;
    copy[index(Param::vibratoDepth)] = 100;
    copy[index(Param::vibratoWidth)] = 100;
    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        main[index(Param::branchBlend)] = blend;
        std::array<float, 800> left {}, right {};
        left[0] = right[0] = 0.5f;
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(main), chain.renderValues(copy, true),
                           chain.order, 120, false, chain.renderSection());
        const auto expectedLeft = blend == 0 ? 192 : 72;
        const auto expectedRight = blend == 0 ? 192 : 312;
        expect(std::ranges::max_element(left) == left.begin() + Engine::latency + expectedLeft
               && std::ranges::max_element(right) == right.begin() + Engine::latency + expectedRight
               && left[Engine::latency] == 0 && right[Engine::latency] == 0,
               "Vibrato tap timing, stereo phase, or isolation between slots was incorrect");
    }
}

void rotaryDsp()
{
    using namespace cyfrin;
    constexpr int sampleRate = 48000;
    constexpr int blockSize = 240;
    constexpr std::array motorRates { 3.9, 5.0 };
    auto values = defaults();
    values[index(Param::rotaryRate)] = 5;
    values[index(Param::rotaryDepth)] = 100;
    values[index(Param::rotaryWidth)] = 0;
    RotarySpeaker speaker;
    speaker.prepare(sampleRate);
    speaker.configure(values, true);

    // The low band is isolated by a constant input. Measure the right carrier's
    // power envelope to identify the predominantly high-band rotation.
    std::array<std::array<double, 2>, 2> lowEnvelope {}, highEnvelope {};
    for (auto block = 0; block < 10 * sampleRate / blockSize; ++block)
    {
        double lowSum = 0, highPower = 0;
        for (auto i = 0; i < blockSize; ++i)
        {
            const auto frame = blockSize * block + i;
            const auto carrier = static_cast<float>(0.2 * std::sin(2 * std::numbers::pi * 4000 * frame / sampleRate));
            const auto output = speaker.process({ 0.3f, carrier });
            lowSum += output[0];
            highPower += static_cast<double>(output[1]) * output[1];
        }
        for (std::size_t rotor = 0; rotor < motorRates.size(); ++rotor)
        {
            const auto phase = 2 * std::numbers::pi * motorRates[rotor] * block * blockSize / sampleRate;
            lowEnvelope[rotor][0] += lowSum * std::cos(phase);
            lowEnvelope[rotor][1] += lowSum * std::sin(phase);
            highEnvelope[rotor][0] += highPower * std::cos(phase);
            highEnvelope[rotor][1] += highPower * std::sin(phase);
        }
    }
    const auto magnitude = [](auto quadratures) { return std::hypot(quadratures[0], quadratures[1]); };
    expect(magnitude(lowEnvelope[0]) > 1000 && magnitude(lowEnvelope[0]) > 20 * magnitude(lowEnvelope[1])
           && magnitude(highEnvelope[1]) > 500 && magnitude(highEnvelope[1]) > 3 * magnitude(highEnvelope[0]),
           "Rotary speaker did not apply distinct drum and horn speeds");

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        speaker.prepare(rate);
        values[index(Param::rotaryRate)] = 0.3f;
        values[index(Param::rotaryDepth)] = 70;
        values[index(Param::rotaryWidth)] = 0;
        speaker.configure(values, true);
        Stereo previous {};
        double separation = 0;
        auto frames = static_cast<int>(rate / 5);
        for (auto i = 0; i < frames; ++i)
        {
            if (i == frames / 4)
            {
                values[index(Param::rotaryRate)] = 7;
                values[index(Param::rotaryWidth)] = 100;
                speaker.configure(values, false);
            }
            const auto input = static_cast<float>(0.3 * std::sin(2 * std::numbers::pi * 350 * i / rate));
            const auto output = speaker.process({ input, input });
            for (std::size_t channel = 0; channel < output.size(); ++channel)
                expect(std::isfinite(output[channel]) && std::abs(output[channel]) < 0.4f
                       && std::abs(output[channel] - previous[channel]) < 0.045f,
                       "Changing the rotary speed or width created a discontinuity");
            if (i < frames / 4)
                expect(output[0] == output[1], "Zero rotary Width shifted the stereo balance");
            separation += std::abs(output[0] - output[1]);
            previous = output;
        }
        expect(separation > 1.0, "Stereo rotary pickup did not create left and right movement");
    }
}

void opticalVibeDsp()
{
    using namespace cyfrin;
    constexpr double sampleRate = 48000;
    auto values = defaults();
    values[index(Param::vibeDepth)] = 0;
    const auto energyRatio = [&](double frequency, float mode)
    {
        OpticalVibe vibe;
        vibe.prepare(sampleRate);
        values[index(Param::vibeMode)] = mode;
        vibe.configure(values, true);
        double dryEnergy = 0, wetEnergy = 0;
        for (int i = 0; i < 9000; ++i)
        {
            const auto dry = static_cast<float>(0.2 * std::sin(2 * std::numbers::pi * frequency * i / sampleRate));
            const auto wet = vibe.process({ dry, 0 });
            expect(wet[1] == 0, "Optical vibe leaked between channels");
            if (i > 4500)
            {
                dryEnergy += static_cast<double>(dry) * dry;
                wetEnergy += static_cast<double>(wet[0]) * wet[0];
            }
        }
        return wetEnergy / dryEnergy;
    };
    constexpr std::array notches { 189.0, 2009.0 };
    for (const auto notch : notches)
    {
        expect(energyRatio(notch, 0) < 1.0e-5, "Chorus mode lost one of the unevenly spaced phase notches");
        expect(std::abs(energyRatio(notch, 1) - 1.0) < 0.01, "Vibrato mode did not remove dry cancellation");
    }
    expect(energyRatio(620.0, 0) > 0.98, "Chorus mode suppressed the pass band between its notches");

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        OpticalVibe vibe;
        vibe.prepare(rate);
        values[index(Param::vibeDepth)] = 40;
        values[index(Param::vibeRate)] = 0.2f;
        values[index(Param::vibeWidth)] = 0;
        values[index(Param::vibeMode)] = 0;
        vibe.configure(values, true);
        Stereo previous {};
        double difference = 0;
        const auto frames = static_cast<int>(rate / 4);
        for (int i = 0; i < frames; ++i)
        {
            if (i == frames / 3)
            {
                values[index(Param::vibeDepth)] = 100;
                values[index(Param::vibeRate)] = 8;
                values[index(Param::vibeWidth)] = 100;
                values[index(Param::vibeMode)] = 1;
                vibe.configure(values, false);
            }
            const auto tone = static_cast<float>(0.3 * std::sin(2 * std::numbers::pi * 420 * i / rate));
            const auto wet = vibe.process({ tone, tone });
            if (i < frames / 3)
                expect(wet[0] == wet[1], "Zero Width spread the optical sweep across channels");
            for (std::size_t channel = 0; channel < wet.size(); ++channel)
                expect(std::isfinite(wet[channel]) && std::abs(wet[channel] - previous[channel]) < 0.06f,
                       "Changing the optical vibe mode or speed caused a discontinuity");
            difference += std::abs(wet[0] - wet[1]);
            previous = wet;
        }
        expect(difference > 1.0, "The optical vibe Width control did not spread the sweep");
    }
}

void opticalVibeRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::vibe) && routing.insert(Slot::vibe2, Slot::vibe)
           && routing.splitBefore(Slot::vibe) && routing.moveToSection(Slot::vibe2, ChainSection::branchB),
           "Optical vibe copies could not be routed on separate branches");
    const auto chain = routing.audioChain();
    const auto membership = SignalRouting::encodeMembership(chain.included);
    const auto supported = slotMaskFor(vibeSlotCount);
    expect(SignalRouting::decodeMembership(membership, supported) == chain.included
           && !SignalRouting::decodeMembership(membership, slotMaskFor(rotarySlotCount))
           && SignalRouting::decodeMembership("4294967295", supported) == supported
           && !SignalRouting::decodeMembership("4294967296", supported),
           "The expanded membership mask lost slot 31 or accepted unsaved slots");

    auto main = defaults();
    main[index(Param::output)] = 0;
    main[index(Param::vibeOn)] = 1;
    main[index(Param::vibeDepth)] = 0;
    auto copy = main;
    copy[index(Param::vibeMode)] = 1;
    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        main[index(Param::branchBlend)] = blend;
        std::array<float, 8192> signal;
        for (std::size_t i = 0; i < signal.size(); ++i)
            signal[i] = static_cast<float>(0.2 * std::sin(2 * std::numbers::pi * 2009 * static_cast<double>(i) / 48000));
        engine.processRack(signal.data(), nullptr, signal.size(), chain.renderValues(main), chain.renderValues(copy, true),
                           chain.order, 120, false, chain.renderSection());
        double energy = 0;
        for (std::size_t i = signal.size() / 2; i < signal.size(); ++i)
            energy += static_cast<double>(signal[i]) * signal[i];
        expect(blend == 0 ? energy < 0.001 : energy > 80,
               "The two optical vibe slots did not retain independent modes");
    }
}

void autoPanDsp()
{
    using namespace cyfrin;
    constexpr int period = 12000; // 4 Hz at 48 kHz.
    constexpr float source = 0.3f;
    auto values = defaults();
    values[index(Param::autoPanRate)] = 4;
    values[index(Param::autoPanDepth)] = 100;
    for (const auto& [shape, position] : { std::pair { 0.0f, std::sqrt(0.5f) },
                                          std::pair { 50.0f, 0.5f }, std::pair { 100.0f, 1.0f } })
    {
        StereoAutoPan panner;
        panner.prepare(48000);
        values[index(Param::autoPanShape)] = shape;
        panner.configure(values, true);
        for (int frame = 0; frame <= period; ++frame)
        {
            const auto output = panner.process({ source, source });
            const auto power = output[0] * output[0] + output[1] * output[1];
            expect(std::abs(power - 2 * source * source) < 1.0e-6f,
                   "Panning changed the total power of a centered input");
            if (frame == period / 8)
                expect(std::abs(output[0] - source * std::sqrt(1.0f - position)) < 1.0e-5f,
                       "Auto-pan Shape did not reach its expected landmark");
            if (frame == period / 4)
                expect(output[0] < 0.0001f && output[1] > 0.42f, "The sweep did not reach hard right");
            if (frame == 3 * period / 4)
                expect(output[1] < 0.0001f && output[0] > 0.42f, "The sweep did not reach hard left");
            if (frame == period)
                expect(std::abs(output[0] - source) < 1.0e-6f && std::abs(output[1] - source) < 1.0e-6f,
                       "The sweep did not return to the center at the end of its period");
        }
    }

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        StereoAutoPan panner;
        panner.prepare(rate);
        values[index(Param::autoPanRate)] = 0.1f;
        values[index(Param::autoPanDepth)] = 0;
        values[index(Param::autoPanShape)] = 0;
        panner.configure(values, true);
        expect(panner.process({ source, -0.1f }) == Stereo { source, -0.1f },
               "Zero auto-pan Depth changed the stereo input");

        values[index(Param::autoPanRate)] = 12;
        values[index(Param::autoPanDepth)] = 100;
        values[index(Param::autoPanShape)] = 100;
        panner.configure(values, false);
        auto previous = source;
        for (int frame = 0; frame < static_cast<int>(rate / 4); ++frame)
        {
            const auto output = panner.process({ source, 0 });
            expect(std::isfinite(output[0]) && output[1] == 0 && std::abs(output[0] - previous) < 0.02f,
                   "Auto-pan automation produced a discontinuity or crossed channels");
            previous = output[0];
        }
    }
}

void autoPanRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::autoPan) && routing.insert(Slot::autoPan2, Slot::autoPan)
           && routing.splitBefore(Slot::autoPan) && routing.moveToSection(Slot::autoPan2, ChainSection::branchB),
           "Auto-pan instances could not be routed independently");
    const auto chain = routing.audioChain();
    const auto membership = SignalRouting::encodeMembership(chain.included);
    const auto supported = slotMaskFor(autoPanSlotCount);
    expect(SignalRouting::decodeMembership(membership, supported) == chain.included
           && !SignalRouting::decodeMembership(membership, slotMaskFor(vibeSlotCount))
           && SignalRouting::decodeMembership("17179869183", supported) == supported
           && !SignalRouting::decodeMembership("17179869184", supported),
           "Rack membership lost the new slots above bit 31");

    auto main = defaults();
    main[index(Param::output)] = 0;
    main[index(Param::autoPanOn)] = 1;
    main[index(Param::autoPanDepth)] = 0;
    auto copy = main;
    copy[index(Param::autoPanRate)] = 4;
    copy[index(Param::autoPanDepth)] = 100;
    copy[index(Param::autoPanShape)] = 100;
    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        main[index(Param::branchBlend)] = blend;
        std::array<float, 4800> left, right;
        left.fill(0.3f);
        right.fill(0.3f);
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(main), chain.renderValues(copy, true),
                           chain.order, 120, false, chain.renderSection());
        expect(std::all_of(right.begin(), right.begin() + Engine::latency, [](float sample) { return sample == 0; })
               && right[Engine::latency] > 0.15f, "Auto-pan changed the rack latency");
        if (blend == 0)
            expect(left.back() == 0.3f && right.back() == 0.3f, "The copy changed the primary panner's Depth");
        else
            expect(left.back() < 0.001f && right.back() > 0.42f, "The auto-pan copy did not use its own settings");
    }
}

void modulationRack(cyfrin::Effect effect, cyfrin::Param depth, cyfrin::Param mix,
                    std::size_t tap, std::size_t legacySlots)
{
    using namespace cyfrin;
    const auto original = primarySlot(effect);
    const auto duplicate = duplicateSlot(effect);
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(original) && routing.insert(duplicate, original)
           && routing.splitBefore(original) && routing.moveToSection(duplicate, ChainSection::branchB),
           "A modulation pedal and its copy could not be routed to separate branches");
    const auto chain = routing.audioChain();
    expect(chain.parallel == ParallelSection { 0, 1, 1 } &&
           SignalRouting::decodeRack(SignalRouting::encodeRack(chain.order)) == chain.order,
           "Saving the modulation pedal changed the branch layout or slot IDs");
    const auto modules = SignalRouting::encodeMembership(chain.included | studioEffects);
    expect(SignalRouting::decodeMembership(modules, allSlots) == (chain.included | studioEffects)
           && !SignalRouting::decodeMembership(modules, slotMaskFor(legacySlots)),
           "The membership mask did not distinguish the new slots from legacy state");

    auto main = defaults();
    main[index(Param::output)] = 0;
    main[index(effectSwitches[static_cast<std::size_t>(effect)])] = 1;
    main[index(depth)] = 0;
    auto copy = main;
    main[index(mix)] = 0;
    copy[index(mix)] = 100;
    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        main[index(Param::branchBlend)] = blend;
        std::array<float, 1200> audio {};
        audio[0] = 0.5f;
        engine.processRack(audio.data(), nullptr, audio.size(), chain.renderValues(main), chain.renderValues(copy, true),
                           chain.order, 120, false, chain.renderSection());
        if (blend == 0)
            expect(audio[Engine::latency] == 0.5f && audio[Engine::latency + 1] == 0,
                   "The dry modulation branch changed the rig's reported latency or inherited the copy's Mix");
        else if (tap > 0)
            expect(audio[Engine::latency] == 0 && audio[Engine::latency + tap] > 0.2f,
                   "The wet modulation copy inherited the primary Mix or got misaligned");
        else
            expect(audio[Engine::latency] > 0.1f && audio[Engine::latency] < 0.48f
                   && std::abs(audio[Engine::latency + 1]) > 0.01f,
                   "The wet phaser copy did not change phase at the existing rack latency");
    }
}
} // namespace

void runOtherModulationTests()
{
    tremoloDsp();
    tremoloRack();
    harmonicTremoloDsp();
    harmonicTremoloRack();
    vibratoDsp();
    vibratoRack();
    rotaryDsp();
    opticalVibeDsp();
    opticalVibeRack();
    autoPanDsp();
    autoPanRack();
    modulationRack(cyfrin::Effect::chorus, cyfrin::Param::chorusDepth, cyfrin::Param::chorusMix, 672, cyfrin::dualRigSlotCount);
    modulationRack(cyfrin::Effect::flanger, cyfrin::Param::flangerDepth, cyfrin::Param::flangerMix, 144, cyfrin::chorusSlotCount);
    modulationRack(cyfrin::Effect::phaser, cyfrin::Param::phaserDepth, cyfrin::Param::phaserMix, 0, cyfrin::flangerSlotCount);
    modulationRack(cyfrin::Effect::rotary, cyfrin::Param::rotaryDepth, cyfrin::Param::rotaryMix, 96, cyfrin::vibratoSlotCount);
}
} // namespace cyfrin::test
