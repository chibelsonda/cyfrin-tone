#include "TestSuites.h"
#include "TestSupport.h"
#include "features/effects/modulation/FourStagePhaser.h"
#include "features/effects/modulation/MultiStagePhaser.h"

#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>

namespace cyfrin::test
{
namespace
{
void phaserDsp()
{
    using namespace cyfrin;
    constexpr auto sampleRate = 48000.0;
    constexpr auto center = 620.0;
    const auto warpedCenter = std::tan(std::numbers::pi * center / sampleRate);
    const auto firstNotch = std::atan(warpedCenter * std::tan(std::numbers::pi / 8)) * sampleRate / std::numbers::pi;
    const auto secondNotch = std::atan(warpedCenter * std::tan(3 * std::numbers::pi / 8)) * sampleRate / std::numbers::pi;
    auto values = defaults();
    values[index(Param::phaserDepth)] = 0;
    values[index(Param::phaserFeedback)] = 0;
    const auto relativeEnergy = [&](double hertz, float mix)
    {
        FourStagePhaser phaser;
        phaser.prepare(sampleRate);
        values[index(Param::phaserMix)] = mix;
        phaser.configure(values, true);
        double wetEnergy = 0, dryEnergy = 0;
        for (int i = 0; i < 6000; ++i)
        {
            const auto dry = static_cast<float>(0.2 * std::sin(2 * std::numbers::pi * hertz * i / sampleRate));
            const auto wet = phaser.process({ dry, 0 });
            expect(wet[1] == 0, "The phaser leaked between channels");
            if (i >= 3000)
            {
                wetEnergy += static_cast<double>(wet[0]) * wet[0];
                dryEnergy += static_cast<double>(dry) * dry;
            }
        }
        return wetEnergy / dryEnergy;
    };
    expect(relativeEnergy(firstNotch, 50) < 1.0e-6 && relativeEnergy(secondNotch, 50) < 1.0e-6
           && relativeEnergy(center, 50) > 0.99, "The four all-pass stages did not form two notches at equal mix");
    for (const auto tone : { firstNotch, center, secondNotch })
        expect(std::abs(relativeEnergy(tone, 100) - 1.0) < 0.01, "The wet-only all-pass cascade changed the tone level");

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        FourStagePhaser phaser;
        phaser.prepare(rate);
        values[index(Param::phaserRate)] = 5;
        values[index(Param::phaserDepth)] = 100;
        values[index(Param::phaserFeedback)] = 65;
        values[index(Param::phaserWidth)] = 100;
        values[index(Param::phaserMix)] = 50;
        phaser.configure(values, true);
        const auto activeFrames = static_cast<int>(rate * 0.10);
        float channelDifference = 0;
        for (int i = 0; i < 3 * activeFrames; ++i)
        {
            if (i == activeFrames / 2)
            {
                values[index(Param::phaserFeedback)] = -65;
                phaser.configure(values, false);
            }
            const auto input = i < activeFrames
                ? static_cast<float>(0.18 * std::sin(2 * std::numbers::pi * 515 * i / rate)) : 0.0f;
            const auto output = phaser.process({ input, input });
            expect(std::isfinite(output[0]) && std::isfinite(output[1]) && std::abs(output[0]) < 1.0f
                   && std::abs(output[1]) < 1.0f, "Live phaser feedback became unstable");
            if (i < activeFrames)
                channelDifference += std::abs(output[0] - output[1]);
            if (i >= 2 * activeFrames)
                expect(std::abs(output[0]) < 0.001f && std::abs(output[1]) < 0.001f,
                       "Phaser feedback did not decay after the input stopped");
        }
        expect(channelDifference > 1.0f, "The stereo phaser did not create independent left and right sweeps");
    }
}

void multiStagePhaserDsp()
{
    using namespace cyfrin;
    constexpr double sampleRate = 48000;
    auto fixed = defaults();
    fixed[index(Param::multiStagePhaserDepth)] = 0;
    fixed[index(Param::multiStagePhaserFeedback)] = 0;
    fixed[index(Param::multiStagePhaserMix)] = 50;
    for (std::size_t mode = 0; mode < MultiStagePhaser::stageCounts.size(); ++mode)
    {
        MultiStagePhaser phaser;
        phaser.prepare(sampleRate);
        fixed[index(Param::multiStagePhaserStages)] = static_cast<float>(mode);
        phaser.configure(fixed, true);
        std::array<float, 2048> impulse {};
        for (std::size_t i = 0; i < impulse.size(); ++i)
        {
            const auto sample = phaser.process({ i == 0 ? 1.0f : 0.0f, 0.0f });
            expect(sample[1] == 0, "Multi-stage phaser leaked into the idle channel");
            impulse[i] = sample[0];
        }

        std::size_t notches = 0;
        double older = 1.0, previous = 1.0;
        for (double frequency = 30; frequency <= 18000; frequency *= 1.015)
        {
            const auto rotation = std::polar(1.0, -2.0 * std::numbers::pi * frequency / sampleRate);
            auto phase = std::complex<double> { 1.0 };
            auto response = std::complex<double> {};
            for (const auto tap : impulse)
            {
                response += static_cast<double>(tap) * phase;
                phase *= rotation;
            }
            const auto energy = std::norm(response);
            if (previous < 0.001 && previous < older && previous < energy)
                ++notches;
            older = previous;
            previous = energy;
        }
        expect(notches == MultiStagePhaser::stageCounts[mode] / 2,
               "The phaser stage selector did not produce three, four, and six notches");
    }

    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        MultiStagePhaser phaser;
        phaser.prepare(rate);
        auto moving = defaults();
        moving[index(Param::multiStagePhaserRate)] = 5;
        moving[index(Param::multiStagePhaserDepth)] = 100;
        moving[index(Param::multiStagePhaserWidth)] = 100;
        moving[index(Param::multiStagePhaserFeedback)] = 60;
        moving[index(Param::multiStagePhaserMix)] = 50;
        moving[index(Param::multiStagePhaserStages)] = 0;
        phaser.configure(moving, true);
        const auto duration = static_cast<int>(rate / 5.0);
        Stereo previous {};
        double difference = 0.0;
        for (int frame = 0; frame < 2 * duration; ++frame)
        {
            if (frame == duration / 4 || frame == duration / 2 || frame == 3 * duration / 4)
            {
                const auto previousChoice = moving[index(Param::multiStagePhaserStages)];
                moving[index(Param::multiStagePhaserStages)] = previousChoice == 0 ? 2.0f : previousChoice - 1.0f;
                moving[index(Param::multiStagePhaserFeedback)] *= -1;
                phaser.configure(moving, false);
            }
            const auto input = frame < duration
                ? static_cast<float>(0.15 * std::sin(2.0 * std::numbers::pi * 411.0 * frame / rate)) : 0.0f;
            const auto output = phaser.process({ input, input });
            for (std::size_t channel = 0; channel < output.size(); ++channel)
            {
                expect(std::isfinite(output[channel]) && std::abs(output[channel]) < 0.8f,
                       "Stage switching or feedback destabilized the multi-stage phaser");
                if (frame != duration)
                    expect(std::abs(output[channel] - previous[channel]) < 0.12f, "Stage automation caused a discontinuity");
                if (frame >= 7 * duration / 4)
                    expect(std::abs(output[channel]) < 0.001f, "Phaser regeneration did not decay");
            }
            previous = output;
            if (frame < duration)
                difference += std::abs(output[0] - output[1]);
        }
        expect(difference > 0.01 * duration, "Multi-stage phaser Width did not produce stereo motion");
        moving[index(Param::multiStagePhaserMix)] = 0;
        phaser.configure(moving, true);
        constexpr Stereo dry { 0.45f, -0.32f };
        expect(phaser.process(dry) == dry, "Multi-stage phaser was not transparent at zero Mix");
    }
}
} // namespace

void runPhaserTests()
{
    phaserDsp();
    multiStagePhaserDsp();
}
} // namespace cyfrin::test
