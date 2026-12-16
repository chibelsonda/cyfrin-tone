#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cyfrin::test
{
namespace
{
/// Check that every factory cabinet gives the room its own delayed output.
void verifyModeledReflections()
{
    for (const auto rate : { 48000.0, 192000.0 })
        for (const auto& info : cabinetModels)
        {
            const auto impulse = cabinetRoomImpulse(rate, info.model);
            const auto first = std::ranges::find_if(impulse, [](float value) { return value != 0.0f; });
            expect(first != impulse.end() && first - impulse.begin() > 0.002 * rate,
                   "The room response was silent or included a direct arrival");
            expect(std::ranges::all_of(impulse, [](float value) { return std::isfinite(value); }),
                   "The room response contained an invalid sample");
        }
}

/// Compare the room return with a separate reflection-only reference using the same output filters.
void verifyRoomMix(CabinetConvolution mode, double rate)
{
    constexpr CabinetVoicing voicing { CabinetModel::foundry, CabinetMicrophone::coilD1, CabinetMicrophone::weftR1 };
    const auto room = cabinetRoomImpulse(rate, voicing.model);
    auto dry = Engine::prepareCabinet(rate, {}, voicing, mode);
    auto mixed = Engine::prepareCabinet(rate, {}, voicing, mode);
    auto moving = Engine::prepareCabinet(rate, {}, voicing, mode);
    Cabinet reflections;
    reflections.prepare(rate, room, {}, mode);

    auto settings = defaults();
    settings[index(Param::cabMicBlend)] = 35.0f;
    settings[index(Param::cabMicDelay)] = -1.5f;
    settings[index(Param::cabMicInvert)] = 1.0f;
    settings[index(Param::cabLevel)] = -3.0f;
    for (auto* cabinet : { dry.get(), moving.get(), &reflections })
        cabinet->configure(settings, true);
    settings[index(Param::cabRoom)] = 75.0f;
    mixed->configure(settings, true);
    moving->configure(settings, false);

    std::array<OnePole, 2> roomLow, roomHigh;
    const auto lowCut = lowpassCoefficient(param(settings, Param::cabLowCut), rate);
    const auto highCut = lowpassCoefficient(param(settings, Param::cabHighCut), rate);
    const auto outputGain = dbToGain(param(settings, Param::cabLevel));
    constexpr std::array<std::size_t, 2> excitationFrame { 0, 77 };
    constexpr std::array excitationLevel { 0.5f, -0.4f };
    const auto& convolution = cabinetConvolutionInfo(mode);
    const auto roomFrames = std::min(room.size(), convolution.impulseSamples);
    double wetEnergy = 0;
    const auto duration = static_cast<std::size_t>(rate * 0.085);
    for (std::size_t frame = 0; frame < duration; ++frame)
    {
        // The two channel FFT phases differ, so delayed impulses test both channels independently.
        const Stereo input { frame == excitationFrame[0] ? excitationLevel[0] : 0.0f,
                             frame == excitationFrame[1] ? excitationLevel[1] : 0.0f };
        const auto direct = dry->process(input);
        const auto wet = reflections.process(input);
        const auto full = mixed->process(input);
        const auto ramp = moving->process(input);
        const auto elapsed = static_cast<double>(frame + 1) / rate;
        const auto target = 0.75f * static_cast<float>(-std::expm1(-elapsed / 0.015));
        for (std::size_t channel = 0; channel < full.size(); ++channel)
        {
            expect(std::abs(full[channel] - (direct[channel] + 0.75f * wet[channel])) < 2.0e-6f,
                   "Room ambience changed the close mics, stereo isolation, or partition delay");
            // The changing room gain precedes the shared cuts, whose history includes earlier gain values.
            const auto start = convolution.partitionSize + excitationFrame[channel];
            const auto raw = frame >= start && frame - start < roomFrames ? excitationLevel[channel] * room[frame - start] : 0.0f;
            const auto weighted = raw * target;
            const auto expectedRoom = roomHigh[channel].process(
                weighted - roomLow[channel].process(weighted, lowCut), highCut) * outputGain;
            expect(std::abs(ramp[channel] - (direct[channel] + expectedRoom)) < 2.0e-6f,
                   "The room automation failed to ramp the independent reflection path");
            wetEnergy += static_cast<double>(wet[channel]) * wet[channel];
        }
    }
    expect(wetEnergy > 1.0e-5, "The modeled reflections were inaudible in the mixed response");
}

/// Ensure inactivity clears the return on reuse and imported IRs leave the room mix unused.
void verifyRoomOff()
{
    constexpr double rate = 48000.0;
    Cabinet dry;
    dry.prepare(rate, cabinetImpulse(rate));
    auto mixed = Engine::prepareCabinet(rate);
    auto settings = defaults();
    dry.configure(settings, true);
    mixed->configure(settings, true);
    for (std::size_t i = 0; i < 3000; ++i)
    {
        const Stereo input { i == 0 ? 0.5f : 0.0f, 0.0f };
        expect(mixed->process(input) == dry.process(input), "Room zero altered the original cabinet");
    }

    settings[index(Param::cabRoom)] = 100.0f;
    mixed->configure(settings, true);
    const Stereo input { 0.3f, 0.0f };
    mixed->process(input);
    dry.process(input);
    settings[index(Param::cabRoom)] = 0.0f;
    mixed->configure(settings, true);
    for (std::size_t i = 0; i < 800; ++i)
        expect(mixed->process({}) == dry.process({}), "Disabling room left a reflection at zero gain");
    settings[index(Param::cabRoom)] = 100.0f;
    mixed->configure(settings, true);
    for (std::size_t i = 0; i < 3000; ++i)
        expect(mixed->process({}) == dry.process({}), "Re-enabling room replayed stale reflections");

    const std::array imported { 0.6f, 0.2f, -0.1f };
    auto asImported = Engine::prepareCabinet(rate, imported);
    auto importedReference = Engine::prepareCabinet(rate, imported);
    asImported->configure(settings, true);
    settings[index(Param::cabRoom)] = 0.0f;
    importedReference->configure(settings, true);
    for (std::size_t i = 0; i < 3000; ++i)
    {
        const auto frame = i == 0 ? input : Stereo {};
        expect(asImported->process(frame) == importedReference->process(frame), "Room altered an imported cabinet IR");
    }
}
} // namespace

/// Exercise the same cabinet factory and convolution modes used by the engine.
void runCabinetRoomTests()
{
    verifyModeledReflections();
    for (const auto& info : cabinetConvolutionModes)
        for (const auto rate : { 48000.0, 192000.0 })
            verifyRoomMix(info.mode, rate);
    verifyRoomOff();
}
} // namespace cyfrin::test
