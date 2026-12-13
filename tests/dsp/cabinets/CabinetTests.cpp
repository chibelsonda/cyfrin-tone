#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

namespace cyfrin::test
{
namespace
{
void cabinetSwap()
{
    auto values = cyfrin::defaults();
    for (auto command : cyfrin::effectSwitches)
        values[cyfrin::index(command)] = 0;
    values[cyfrin::index(cyfrin::Param::cabOn)] = 1;
    values[cyfrin::index(cyfrin::Param::output)] = 0;
    cyfrin::Engine engine;
    engine.prepare(48000);
    std::array<float, 2048> buffer {};
    buffer[0] = 0.5f;
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    float impulse = 1.0f;
    engine.publishCabinet(cyfrin::Engine::prepareCabinet(48000, std::span(&impulse, 1)));
    buffer.fill(0);
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    buffer[0] = 0.5f;
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    expect(buffer[cyfrin::Engine::latency] > 0.25f, "Imported cabinet did not replace the factory impulse");
    engine.publishCabinet(cyfrin::Engine::prepareCabinet(48000));
    engine.process(buffer.data(), nullptr, buffer.size(), values);
}

void modeledCabinets()
{
    using namespace cyfrin;
    const auto response = [](std::span<const float> impulse, double rate, double frequency)
    {
        std::complex<double> sum {};
        const auto step = -2.0 * std::numbers::pi * frequency / rate;
        for (std::size_t i = 0; i < impulse.size(); ++i)
            sum += static_cast<double>(impulse[i]) * std::polar(1.0, step * static_cast<double>(i));
        return std::abs(sum);
    };
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
    {
        const auto bedrock = cabinetImpulse(rate, CabinetModel::bedrock);
        const auto foundry = cabinetImpulse(rate, CabinetModel::foundry);
        const auto bramble = cabinetImpulse(rate, CabinetModel::bramble);
        const auto anvil = cabinetImpulse(rate, CabinetModel::anvil);
        const auto windrow = cabinetImpulse(rate, CabinetModel::windrow);
        const auto kindling = cabinetImpulse(rate, CabinetModel::kindling);
        const auto lark = cabinetImpulse(rate, CabinetModel::lark);
        const auto crossbeam = cabinetImpulse(rate, CabinetModel::crossbeam);
        const auto base = response(bedrock, rate, 110.0);
        expect(bedrock.size() == static_cast<std::size_t>(rate * 0.045) && bedrock.front() > 0.0f,
               "The modeled bass cabinet added onset latency or used the wrong frame count");
        expect(response(bedrock, rate, 31.0) > 0.60 * base
               && response(bedrock, rate, 41.0) / base
                    > response(foundry, rate, 41.0) / response(foundry, rate, 110.0) * 1.10,
               "Bedrock did not extend the cabinet response into the bass range");
        expect(response(bedrock, rate, 20.0) < 0.39 * base && response(bedrock, rate, 8000.0) < 0.28 * base,
               "Bedrock did not roll off sub-bass and high frequencies");
        const auto brambleLow = response(bramble, rate, 110.0);
        const auto brambleMid = response(bramble, rate, 700.0);
        expect(bramble.size() == static_cast<std::size_t>(rate * 0.036) && bramble.front() > 0.0f,
               "Bramble added onset latency or used the wrong frame count");
        expect(response(bramble, rate, 41.0) / brambleLow < response(bedrock, rate, 41.0) / base * 0.75,
               "Bramble did not soften the low end relative to Bedrock");
        expect(brambleMid > 1.5 * brambleLow && response(bramble, rate, 8000.0) < 0.25 * brambleMid,
               "Bramble lost its midrange emphasis or speaker roll-off");

        const auto anvilLowMid = response(anvil, rate, 180.0);
        const auto anvilMid = response(anvil, rate, 700.0);
        expect(anvil.size() == static_cast<std::size_t>(rate * 0.030) && anvil.front() > 0.0f,
               "Anvil added onset latency or used the wrong frame count");
        expect(response(anvil, rate, 41.0) < 0.26 * anvilLowMid
               && anvilLowMid / anvilMid > 1.35 * response(bramble, rate, 180.0) / brambleMid,
               "Anvil did not retain low mids and roll off bass below the sealed enclosure's passband");
        expect(response(anvil, rate, 2100.0) < 0.75 * std::min(response(anvil, rate, 1400.0), response(anvil, rate, 3200.0))
               && response(anvil, rate, 8000.0) < 0.26 * anvilMid,
               "Anvil lost its two-driver cancellation dip or high-frequency roll-off");

        const auto windrowMid = response(windrow, rate, 1000.0);
        expect(windrow.size() == static_cast<std::size_t>(rate * 0.034) && windrow.front() > 0.0f,
               "Windrow added onset latency or used the wrong frame count");
        expect(response(windrow, rate, 41.0) / windrowMid
                    < 0.5 * response(bramble, rate, 41.0) / response(bramble, rate, 1000.0),
               "Windrow lost its lighter low end relative to Bramble");
        expect(response(windrow, rate, 2100.0) > 0.80 * windrowMid
               && response(windrow, rate, 8000.0) < 0.15 * windrowMid,
               "Windrow lost its upper-mid response or speaker roll-off");

        const auto kindlingMid = response(kindling, rate, 1080.0);
        expect(kindling.size() == static_cast<std::size_t>(rate * 0.024) && kindling.front() > 0.0f,
               "Kindling added onset latency or used the wrong frame count");
        expect(response(kindling, rate, 82.0) < 0.24 * kindlingMid
               && response(kindling, rate, 6200.0) < 0.26 * kindlingMid,
               "Kindling lost its practice cabinet bandwidth");
        expect(kindlingMid > 1.14 * response(kindling, rate, 430.0)
               && kindlingMid > 1.18 * response(kindling, rate, 1400.0),
               "Kindling lost its baffle resonance in the midrange");

        const auto larkMid = response(lark, rate, 1000.0);
        expect(lark.size() == static_cast<std::size_t>(rate * 0.028) && lark.front() > 0.0f,
               "Lark added onset latency or used the wrong frame count");
        expect(response(lark, rate, 82.0) / larkMid > 1.8 * response(kindling, rate, 82.0) / kindlingMid,
               "Lark lost its low-end extension relative to Kindling");
        expect(larkMid / response(lark, rate, 700.0) > 1.3 * response(bramble, rate, 1000.0) / brambleMid
               && response(lark, rate, 8000.0) < 0.34 * larkMid,
               "Lark lost its broader midrange or high-frequency roll-off");

        const auto crossbeamMid = response(crossbeam, rate, 700.0);
        expect(crossbeam.size() == static_cast<std::size_t>(rate * 0.038) && crossbeam.front() > 0.0f,
               "Crossbeam added onset latency or used the wrong frame count");
        expect(response(crossbeam, rate, 82.0) / crossbeamMid
                    > 1.26 * response(windrow, rate, 82.0) / response(windrow, rate, 700.0),
               "Crossbeam lost its fuller low end relative to Windrow");
        expect(response(crossbeam, rate, 3400.0) < 0.26 * crossbeamMid
               && response(crossbeam, rate, 6000.0) < 0.18 * crossbeamMid,
               "Crossbeam lost its four-driver interference or speaker roll-off");

        const auto closeMic = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::coilD1);
        expect(closeMic.size() == crossbeam.size() && closeMic.front() > 2.0f * crossbeam.front(),
               "Coil D1 lost its near-driver weighting or added onset delay");
        expect(response(closeMic, rate, 3400.0) > 2.2 * response(crossbeam, rate, 3400.0)
               && response(closeMic, rate, 8000.0) < 0.45 * response(closeMic, rate, 700.0),
               "Coil D1 lost its upper-mid response or high-frequency roll-off");

        const auto onAxisMic = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::coilD1OnAxis);
        expect(onAxisMic.size() == closeMic.size() && onAxisMic.front() > 1.005f * closeMic.front(),
               "The on-axis mic lost its stronger near-driver arrival or added onset delay");
        expect(response(onAxisMic, rate, 1400.0) > 1.02 * response(closeMic, rate, 1400.0)
               && response(onAxisMic, rate, 2400.0) < 0.996 * response(closeMic, rate, 2400.0),
               "The on-axis and angled mic responses no longer reflect their different paths");

        const auto midDistance = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::coilD1At25cm);
        const auto coneEdge = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::coilD1EdgeAt25cm);
        expect(midDistance.size() == onAxisMic.size() && coneEdge.size() == onAxisMic.size()
               && midDistance.front() > 0.0f && coneEdge.front() > 0.0f,
               "The 25 cm positions changed the impulse length or added onset delay");
        expect(midDistance.front() < 0.72f * onAxisMic.front()
               && response(midDistance, rate, 1000.0) < 0.50 * response(onAxisMic, rate, 1000.0),
               "Coil D1 at 25 cm lost the wider pickup of the speaker array");
        expect(response(coneEdge, rate, 1400.0) > 1.20 * response(midDistance, rate, 1400.0)
               && response(coneEdge, rate, 4400.0) < 0.70 * response(midDistance, rate, 4400.0),
               "Moving Coil D1 to the cone edge no longer changes the speaker interference");

        const auto ribbon = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::weftR1);
        expect(ribbon.size() == crossbeam.size() && ribbon.front() > 0.0f,
               "Weft R1 used the wrong impulse length or added onset delay");
        expect(response(ribbon, rate, 440.0) > 1.15 * response(onAxisMic, rate, 440.0)
               && response(ribbon, rate, 6000.0) < 0.65 * response(onAxisMic, rate, 6000.0),
               "Weft R1 lost its lower-mid response or softer treble");
        const auto wallStart = static_cast<std::size_t>(0.00318 * rate);
        const auto wallEnd = static_cast<std::size_t>(0.00358 * rate);
        const auto wall = std::span(ribbon).subspan(wallStart, wallEnd - wallStart);
        expect(std::accumulate(wall.begin(), wall.end(), 0.0) < -0.17,
               "Weft R1 lost the opposite-polarity reflection from behind the ribbon");

        const auto condenser = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::folioC1);
        expect(condenser.size() == ribbon.size() && condenser.front() > 0.0f,
               "Folio C1 used the wrong impulse length or added onset delay");
        expect(response(condenser, rate, 6000.0) > 1.65 * response(ribbon, rate, 6000.0)
               && response(condenser, rate, 2400.0) > 1.23 * response(condenser, rate, 1400.0),
               "Folio C1 lost its extended top end or upper-mid response");

        const auto room = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::room41);
        expect(room.size() == static_cast<std::size_t>(rate * 0.058) && room.front() > 0.0f,
               "Room 41 used the wrong impulse length or added onset delay");
        const auto rearStart = static_cast<std::size_t>(0.00418 * rate);
        const auto rearEnd = static_cast<std::size_t>(0.00485 * rate);
        expect(std::accumulate(room.begin() + rearStart, room.begin() + rearEnd, 0.0) < -0.08,
               "Room 41 lost the inverted rear radiation from the open back");

        const auto lateStart = static_cast<std::size_t>(0.007 * rate);
        const auto lateEnd = static_cast<std::size_t>(0.025 * rate);
        const auto lateEnergy = [lateStart, lateEnd](std::span<const float> impulse)
        {
            const auto late = impulse.subspan(lateStart, lateEnd - lateStart);
            return std::inner_product(late.begin(), late.end(), late.begin(), 0.0);
        };
        expect(lateEnergy(room) > 15.0 * lateEnergy(condenser),
               "Room 41 lost the later wall and ceiling arrivals");
    }

    for (const auto rate : { 8000.0, 192000.0 })
    {
        const auto condenser = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::folioC1);
        expect(condenser.front() > 0.0f && std::ranges::all_of(condenser, [](float sample) { return std::isfinite(sample); }),
               "Folio C1 was unstable at a supported sample-rate limit");
        const auto room = cabinetImpulse(rate, CabinetModel::crossbeam, CabinetMicrophone::room41);
        expect(room.front() > 0.0f && std::ranges::all_of(room, [](float sample) { return std::isfinite(sample); }),
               "Room 41 was unstable at a supported sample-rate limit");
        for (const auto microphone : { CabinetMicrophone::coilD1At25cm, CabinetMicrophone::coilD1EdgeAt25cm })
        {
            const auto impulse = cabinetImpulse(rate, CabinetModel::crossbeam, microphone);
            expect(impulse.front() > 0.0f && std::ranges::all_of(impulse, [](float sample) { return std::isfinite(sample); }),
                   "A 25 cm Coil D1 position was unstable at a supported sample-rate limit");
        }
    }

    auto values = defaults();
    for (const auto effect : effectSwitches)
        values[index(effect)] = 0;
    values[index(Param::cabOn)] = 1;
    values[index(Param::output)] = 0;
    const auto verifySwitch = [&values](CabinetModel model, CabinetMicrophone microphone)
    {
        Engine engine;
        engine.prepare(48000);
        engine.publishCabinet(Engine::prepareCabinet(48000, {}, { model, microphone }));
        std::array<float, 4096> switched {}, reference {}, silent {};
        engine.process(switched.data(), nullptr, switched.size(), values);
        switched[0] = reference[0] = 0.45f;
        engine.process(switched.data(), silent.data(), switched.size(), values);
        Engine cleanEngine;
        cleanEngine.prepare(48000, cabinetImpulse(48000, model, microphone));
        cleanEngine.process(reference.data(), nullptr, reference.size(), values);
        expect(switched == reference && switched[Engine::latency] > 0.0f
               && std::ranges::all_of(silent, [](float sample) { return sample == 0.0f; }),
               "Cabinet hot-swap changed latency, shared channel state, or chose the wrong IR");
    };
    for (const auto& cabinet : cabinetModels)
        for (const auto& microphone : cabinetMicrophones)
            if (supportsCabinetMicrophone(cabinet.model, microphone.microphone))
                verifySwitch(cabinet.model, microphone.microphone);
    expect(cabinetModelForId("foundry-4x12") == CabinetModel::foundry
           && cabinetModelForId("bedrock-8x10") == CabinetModel::bedrock
           && cabinetModelForId("bramble-1x12") == CabinetModel::bramble
           && cabinetModelForId("anvil-2x12") == CabinetModel::anvil
           && cabinetModelForId("windrow-2x10") == CabinetModel::windrow
           && cabinetModelForId("kindling-1x8") == CabinetModel::kindling
           && cabinetModelForId("lark-1x10") == CabinetModel::lark
           && cabinetModelForId("crossbeam-4x10") == CabinetModel::crossbeam
           && !cabinetModelForId("unknown"),
           "Cabinet IDs were not validated");
    expect(cabinetMicrophoneForId("coil-d1") == CabinetMicrophone::coilD1
           && cabinetMicrophoneForId("coil-d1-on-axis") == CabinetMicrophone::coilD1OnAxis
           && cabinetMicrophoneForId("weft-r1") == CabinetMicrophone::weftR1
           && cabinetMicrophoneForId("folio-c1") == CabinetMicrophone::folioC1
           && cabinetMicrophoneForId("room-41") == CabinetMicrophone::room41
           && cabinetMicrophoneForId("coil-d1-25cm") == CabinetMicrophone::coilD1At25cm
           && cabinetMicrophoneForId("coil-d1-25cm-edge") == CabinetMicrophone::coilD1EdgeAt25cm
           && cabinetMicrophoneForId("weft-r1-on-axis") == CabinetMicrophone::weftR1OnAxis
           && cabinetMicrophoneForId("folio-c1-on-axis") == CabinetMicrophone::folioC1OnAxis
           && cabinetMicrophoneForId("room-41-centered") == CabinetMicrophone::room41Centered
           && !cabinetMicrophoneForId("unknown")
           && !supportsCabinetMicrophone(CabinetModel::foundry, static_cast<CabinetMicrophone>(cabinetMicrophones.size()))
           && !supportsCabinetMicrophone(static_cast<CabinetModel>(cabinetModels.size()), CabinetMicrophone::factory),
           "Cabinet microphone choices were not validated");
}

void cabinetConvolutionModeAudio()
{
    using namespace cyfrin;
    constexpr auto lateTap = 9000;
    Wave source { 48000, std::vector<float>(lateTap + 1), {} };
    source.left.front() = 0.5f;
    source.left.back() = -0.25f;
    auto settings = defaults();
    for (const auto enabled : effectSwitches)
        settings[index(enabled)] = 0.0f;
    settings[index(Param::input)] = settings[index(Param::output)] = 0.0f;
    settings[index(Param::branchBlend)] = 50.0f;
    constexpr ParallelSection split { 2, 2, 1 };
    Engine engine;

    for (const auto& info : cabinetConvolutionModes)
    {
        const auto impulse = prepareLimitedImpulse(source, 48000, info.impulseSamples, maximumCabinetImpulseSamples);
        const auto latency = Engine::latencyFor(info.mode);
        const auto longResponse = info.mode == CabinetConvolution::extended;
        expect(impulse.size() == (longResponse ? source.left.size() : info.impulseSamples)
               && latency == (info.mode == CabinetConvolution::lowLatency ? 152u : 280u),
               "Cabinet convolution mode did not select its response length or latency");

        for (const auto modeChangedDuringPlayback : { false, true })
        {
            Engine::RigAssets assets;
            for (auto& cabinet : assets.cabinets)
                cabinet = Engine::prepareCabinet(48000, impulse, {}, info.mode);

            if (modeChangedDuringPlayback)
            {
                const auto previous = info.mode == CabinetConvolution::standard
                    ? CabinetConvolution::lowLatency : CabinetConvolution::standard;
                engine.prepareRig(48000, {}, previous);
                std::array<float, 768> silence {};
                engine.processRack(silence.data(), nullptr, silence.size(), settings, settings, defaultRackOrder,
                                   120, false, split);
                engine.replaceCabinets(std::move(assets.cabinets), info.mode, { settings, settings });
            }
            else
                engine.prepareRig(48000, std::move(assets), info.mode);

            const auto render = [&](bool enabled, bool hostBypass)
            {
                auto controls = settings;
                controls[index(Param::cabOn)] = enabled;
                std::vector<float> audio(latency + lateTap + 512);
                engine.processRack(audio.data(), nullptr, audio.size(), controls, settings, defaultRackOrder,
                                   120, hostBypass, split);
                audio.front() = 0.25f;
                engine.processRack(audio.data(), nullptr, audio.size(), controls, settings, defaultRackOrder,
                                   120, hostBypass, split);
                return audio;
            };
            const auto dry = render(false, true);
            expect(dry[latency] == 0.25f && std::count_if(dry.begin(), dry.end(), [](float s) { return s != 0; }) == 1,
                   "Host bypass latency disagreed with the cabinet convolution mode after a live change");
            const auto splitDry = render(false, false);
            expect(splitDry == dry, "Split routing disagreed with the cabinet convolution mode after a live change");
            const auto wet = render(true, false);
            expect(std::abs(wet[latency]) > 0.05f && (std::abs(wet[latency + lateTap]) > 0.01f) == longResponse,
                   "Cabinet wet signal was misaligned or lost the selected FIR tail");
        }
    }
}
} // namespace

void runCabinetTests()
{
    cabinetSwap();
    modeledCabinets();
    cabinetConvolutionModeAudio();
}
} // namespace cyfrin::test
