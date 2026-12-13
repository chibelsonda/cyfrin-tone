#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace cyfrin::test
{
namespace
{
template <typename Reverb>
std::vector<cyfrin::Stereo> reverbImpulseResponse(Reverb& reverb, const cyfrin::Values& values, int rate, std::size_t frames)
{
    reverb.prepare(rate);
    reverb.configure(values, true);
    std::vector<cyfrin::Stereo> response(frames);
    response.front() = reverb.process({ 0.5f, 0.0f });
    for (std::size_t i = 1; i < response.size(); ++i)
        response[i] = reverb.process({});
    return response;
}

double reverbEnergy(const std::vector<cyfrin::Stereo>& response, int start, int end)
{
    double sum = 0;
    for (int i = start; i < end; ++i)
        sum += response[i][0] * response[i][0] + response[i][1] * response[i][1];
    return sum;
}

void roomReverbDsp()
{
    using namespace cyfrin;
    constexpr int rate = 48000;
    Room room;
    auto values = defaults();
    values[index(Param::roomMix)] = 100;
    values[index(Param::roomWidth)] = 100;
    values[index(Param::roomModulation)] = 0;
    const auto impulseResponse = [&] { return reverbImpulseResponse(room, values, rate, rate); };

    for (const auto size : { 50.0f, 150.0f })
        for (const auto preDelay : { 0.0f, 45.0f })
        {
            values[index(Param::roomSize)] = size;
            values[index(Param::roomPreDelay)] = preDelay;
            const auto response = impulseResponse();
            const auto first = std::find_if(response.begin(), response.end(), [](const auto& frame) { return frame[0] > 0.005f; });
            const auto expected = (preDelay + 0.031f * size) * 48.0f;
            expect(first != response.end() && std::abs(static_cast<float>(first - response.begin()) - expected) <= 1.0f,
                   "Room Size or Pre-delay did not move the first reflection");
        }

    values[index(Param::roomSize)] = 100;
    values[index(Param::roomPreDelay)] = 0;
    values[index(Param::roomDecay)] = 0.16f;
    const auto shortRoom = impulseResponse();
    values[index(Param::roomDecay)] = 1.5f;
    const auto longRoom = impulseResponse();
    expect(reverbEnergy(longRoom, 14400, 24000) > 10 * reverbEnergy(shortRoom, 14400, 24000)
           && reverbEnergy(longRoom, 38400, 48000) < 0.2 * reverbEnergy(longRoom, 9600, 19200),
           "Room Decay did not control the tail or the longest tail did not decay");
    expect(std::any_of(longRoom.begin(), longRoom.end(), [](const auto& frame) { return std::abs(frame[0] - frame[1]) > 0.01f; }),
           "The room reflections did not create a stereo image");

    values[index(Param::roomWidth)] = 0;
    const auto mono = impulseResponse();
    expect(std::all_of(mono.begin(), mono.end(), [](const auto& frame) { return frame[0] == frame[1]; }),
           "Zero room Width did not center the wet signal");

    values[index(Param::roomLowCut)] = 600;
    values[index(Param::roomHighCut)] = 1500;
    const auto filtered = impulseResponse();
    const auto amplitude = [](const auto& response, double hz)
    {
        std::complex<double> sum {};
        const auto angle = 2.0 * std::numbers::pi * hz / rate;
        for (std::size_t i = 0; i < response.size(); ++i)
            sum += static_cast<double>(response[i][0]) * std::polar(1.0, -angle * i);
        return std::abs(sum);
    };
    expect(amplitude(filtered, 140) < 0.5 * amplitude(mono, 140) && amplitude(filtered, 5000) < 0.5 * amplitude(mono, 5000),
           "The room output cuts did not attenuate low and high frequencies");

    values = defaults();
    values[index(Param::roomDecay)] = 1.50f;
    values[index(Param::roomModulation)] = 100;
    values[index(Param::roomMix)] = 100;
    for (const auto sampleRate : { 22050.0, 48000.0, 192000.0 })
    {
        room.prepare(sampleRate);
        values[index(Param::roomSize)] = 50;
        values[index(Param::roomPreDelay)] = 0;
        values[index(Param::roomDiffusion)] = 100;
        room.configure(values, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.5 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 3 || frame == 2 * frames / 3)
            {
                const auto larger = frame == frames / 3;
                values[index(Param::roomSize)] = larger ? 150.0f : 50.0f;
                values[index(Param::roomPreDelay)] = larger ? 80.0f : 0.0f;
                values[index(Param::roomDiffusion)] = larger ? 0.0f : 100.0f;
                room.configure(values, false);
            }
            const auto input = static_cast<float>(0.12 * std::sin(2.0 * std::numbers::pi * 230.0 * frame / sampleRate));
            const auto actual = room.process({ input, -0.5f * input });
            for (std::size_t channel = 0; channel < actual.size(); ++channel)
                expect(std::isfinite(actual[channel]) && std::abs(actual[channel]) < 0.6f
                       && std::abs(actual[channel] - previous[channel]) < 0.065f,
                       "Room automation destabilized or interrupted the reflections");
            previous = actual;
        }
    }
}

void plateReverbDsp()
{
    using namespace cyfrin;
    constexpr int rate = 48000;
    Plate plate;
    auto values = defaults();
    values[index(Param::plateMix)] = 100;
    values[index(Param::plateWidth)] = 100;
    values[index(Param::plateModulation)] = 0;
    const auto impulseResponse = [&] { return reverbImpulseResponse(plate, values, rate, 3 * rate); };
    for (const auto size : { 50.0f, 150.0f })
        for (const auto preDelay : { 0.0f, 100.0f })
        {
            values[index(Param::plateSize)] = size;
            values[index(Param::platePreDelay)] = preDelay;
            const auto response = reverbImpulseResponse(plate, values, rate, rate / 4);
            const auto first = std::find_if(response.begin(), response.end(), [](const auto& frame) { return frame[0] > 0.0002f; });
            const auto expected = (preDelay + 0.091f * size) * 48.0f;
            expect(first != response.end() && std::abs(static_cast<float>(first - response.begin()) - expected) <= 1.0f,
                   "Plate Size or Pre-delay did not move the start of the wet signal");
        }

    values[index(Param::platePreDelay)] = 12;
    values[index(Param::plateSize)] = 100;
    values[index(Param::plateDecay)] = 0.40f;
    values[index(Param::plateDamping)] = 14500;
    const auto shortPlate = impulseResponse();
    values[index(Param::plateDecay)] = 5.0f;
    const auto bright = impulseResponse();
    expect(reverbEnergy(bright, 36000, 48000) > 100 * reverbEnergy(shortPlate, 36000, 48000)
           && reverbEnergy(bright, 120000, 144000) < 0.1 * reverbEnergy(bright, 12000, 36000),
           "Plate Decay did not lengthen the tail or the longest tail did not fade");
    double stereoDifference = 0;
    for (const auto& frame : bright)
        stereoDifference += (frame[0] - frame[1]) * (frame[0] - frame[1]);
    expect(stereoDifference > 0.2 * reverbEnergy(bright, 0, 3 * rate), "The plate taps did not create a stereo image");

    values[index(Param::plateDamping)] = 1600;
    const auto dark = impulseResponse();
    const auto trebleEnergy = [](const auto& response)
    {
        double energy = 0;
        for (int i = 9600; i < 48000; ++i)
            for (std::size_t channel = 0; channel < 2; ++channel)
            {
                const auto difference = response[i][channel] - response[i - 1][channel];
                energy += difference * difference;
            }
        return energy;
    };
    expect(trebleEnergy(dark) < 0.3 * trebleEnergy(bright), "Plate Damping did not darken the feedback tail");

    values[index(Param::plateWidth)] = 0;
    const auto centered = reverbImpulseResponse(plate, values, rate, rate / 2);
    expect(std::all_of(centered.begin(), centered.end(), [](const Stereo& frame) { return frame[0] == frame[1]; }),
           "Zero plate Width did not center the wet signal");

    values[index(Param::plateWidth)] = 100;
    values[index(Param::plateModulation)] = 100;
    values[index(Param::plateDamping)] = 14500;
    for (const auto sampleRate : { 22050.0, 48000.0, 192000.0 })
    {
        plate.prepare(sampleRate);
        values[index(Param::plateSize)] = 50;
        values[index(Param::platePreDelay)] = 0;
        values[index(Param::plateDiffusion)] = 100;
        plate.configure(values, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.6 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 3 || frame == 2 * frames / 3)
            {
                const auto larger = frame == frames / 3;
                values[index(Param::plateSize)] = larger ? 150.0f : 50.0f;
                values[index(Param::platePreDelay)] = larger ? 100.0f : 0.0f;
                values[index(Param::plateDiffusion)] = larger ? 0.0f : 100.0f;
                plate.configure(values, false);
            }
            const auto input = static_cast<float>(0.12 * std::sin(2.0 * std::numbers::pi * 230.0 * frame / sampleRate));
            const auto actual = plate.process({ input, -0.5f * input });
            for (std::size_t channel = 0; channel < actual.size(); ++channel)
                expect(std::isfinite(actual[channel]) && std::abs(actual[channel]) < 0.6f
                       && std::abs(actual[channel] - previous[channel]) < 0.065f,
                       "Plate automation destabilized or interrupted the tail");
            previous = actual;
        }
    }
}

void springReverbDsp()
{
    using namespace cyfrin;
    constexpr int rate = 48000;
    Spring spring;
    auto values = defaults();
    values[index(Param::springMix)] = 100;
    values[index(Param::springWidth)] = 100;
    values[index(Param::springModulation)] = 0;
    for (const auto size : { 50.0f, 150.0f })
        for (const auto preDelay : { 0.0f, 80.0f })
        {
            values[index(Param::springSize)] = size;
            values[index(Param::springPreDelay)] = preDelay;
            const auto response = reverbImpulseResponse(spring, values, rate, rate / 4);
            const auto first = std::find_if(response.begin(), response.end(), [](const auto& frame) { return frame[0] > 0.003f; });
            const auto expected = (preDelay + 0.18738f * size) * 48.0f;
            expect(first != response.end() && std::abs(static_cast<float>(first - response.begin()) - expected) <= 1.0f,
                   "Spring Size or Pre-delay did not move the first pickup");
        }

    values[index(Param::springSize)] = 100;
    values[index(Param::springPreDelay)] = 0;
    values[index(Param::springDecay)] = 0.30f;
    values[index(Param::springDiffusion)] = 0;
    const auto clean = reverbImpulseResponse(spring, values, rate, rate);
    values[index(Param::springDiffusion)] = 100;
    const auto shortSpring = reverbImpulseResponse(spring, values, rate, rate);
    expect(reverbEnergy(shortSpring, 925, 1100) > 2.0 * reverbEnergy(clean, 925, 1100),
           "The dispersive filters did not spread the first pickup response");

    values[index(Param::springDecay)] = 3.50f;
    const auto longSpring = reverbImpulseResponse(spring, values, rate, 2 * rate);
    expect(reverbEnergy(longSpring, 24000, 48000) > 20 * reverbEnergy(shortSpring, 24000, 48000)
           && reverbEnergy(longSpring, 72000, 96000) < 0.1 * reverbEnergy(longSpring, 9600, 33600),
           "Spring Decay did not lengthen the tail or the longest tail did not fade");
    expect(std::any_of(longSpring.begin(), longSpring.end(), [](const Stereo& frame) { return std::abs(frame[0] - frame[1]) > 0.01f; }),
           "Independent spring pickups did not create a stereo image");

    values[index(Param::springWidth)] = 0;
    const auto centered = reverbImpulseResponse(spring, values, rate, rate / 2);
    expect(std::all_of(centered.begin(), centered.end(), [](const Stereo& frame) { return frame[0] == frame[1]; }),
           "Zero spring Width did not center the wet signal");

    values[index(Param::springWidth)] = 100;
    values[index(Param::springModulation)] = 100;
    values[index(Param::springDamping)] = 10500;
    for (const auto sampleRate : { 22050.0, 48000.0, 192000.0 })
    {
        spring.prepare(sampleRate);
        values[index(Param::springSize)] = 50;
        values[index(Param::springPreDelay)] = 0;
        values[index(Param::springDiffusion)] = 100;
        spring.configure(values, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.6 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 3 || frame == 2 * frames / 3)
            {
                const auto larger = frame == frames / 3;
                values[index(Param::springSize)] = larger ? 150.0f : 50.0f;
                values[index(Param::springPreDelay)] = larger ? 80.0f : 0.0f;
                values[index(Param::springDiffusion)] = larger ? 0.0f : 100.0f;
                spring.configure(values, false);
            }
            const auto input = static_cast<float>(0.12 * std::sin(2.0 * std::numbers::pi * 420.0 * frame / sampleRate));
            const auto actual = spring.process({ input, -0.5f * input });
            for (std::size_t channel = 0; channel < actual.size(); ++channel)
                expect(std::isfinite(actual[channel]) && std::abs(actual[channel]) < 0.6f
                       && std::abs(actual[channel] - previous[channel]) < 0.095f,
                       "Spring automation destabilized or interrupted the tail");
            previous = actual;
        }
    }
}

void chamberReverbDsp()
{
    using namespace cyfrin;
    constexpr int rate = 48000;
    Chamber chamber;
    auto values = defaults();
    values[index(Param::chamberMix)] = 100;
    values[index(Param::chamberWidth)] = 100;
    values[index(Param::chamberModulation)] = 0;
    constexpr Stereo firstReflection { 3.099f, 3.910f };
    for (const auto size : { 50.0f, 150.0f })
        for (const auto preDelay : { 0.0f, 120.0f })
        {
            values[index(Param::chamberSize)] = size;
            values[index(Param::chamberPreDelay)] = preDelay;
            const auto response = reverbImpulseResponse(chamber, values, rate, rate / 4);
            for (std::size_t mic = 0; mic < firstReflection.size(); ++mic)
            {
                const auto first = std::find_if(response.begin(), response.end(), [mic](const auto& frame) { return frame[mic] > 0.001f; });
                const auto expected = (preDelay + firstReflection[mic] * 0.01f * size) * 48.0f;
                expect(first != response.end() && std::abs(static_cast<float>(first - response.begin()) - expected) <= 1.0f,
                       "The chamber microphone did not receive its expected first reflection");
            }
        }

    values[index(Param::chamberSize)] = 100;
    values[index(Param::chamberPreDelay)] = 0;
    values[index(Param::chamberDecay)] = 0.35f;
    const auto shortChamber = reverbImpulseResponse(chamber, values, rate, 3 * rate);
    values[index(Param::chamberDecay)] = 4.50f;
    const auto longChamber = reverbImpulseResponse(chamber, values, rate, 3 * rate);
    expect(reverbEnergy(longChamber, 24000, 48000) > 20 * reverbEnergy(shortChamber, 24000, 48000)
           && reverbEnergy(longChamber, 120000, 144000) < 0.1 * reverbEnergy(longChamber, 9600, 33600),
           "Chamber Decay did not lengthen the tail or the longest tail did not fade");

    values[index(Param::chamberWidth)] = 0;
    const auto centered = reverbImpulseResponse(chamber, values, rate, rate / 2);
    expect(std::all_of(centered.begin(), centered.end(), [](const Stereo& frame) { return frame[0] == frame[1]; }),
           "Zero chamber Width did not center the wet signal");

    values[index(Param::chamberWidth)] = 100;
    values[index(Param::chamberModulation)] = 100;
    for (const auto sampleRate : { 22050.0, 48000.0, 192000.0 })
    {
        chamber.prepare(sampleRate);
        values[index(Param::chamberSize)] = 50;
        values[index(Param::chamberPreDelay)] = 0;
        values[index(Param::chamberDiffusion)] = 100;
        chamber.configure(values, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.6 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 3 || frame == 2 * frames / 3)
            {
                const auto larger = frame == frames / 3;
                values[index(Param::chamberSize)] = larger ? 150.0f : 50.0f;
                values[index(Param::chamberPreDelay)] = larger ? 120.0f : 0.0f;
                values[index(Param::chamberDiffusion)] = larger ? 0.0f : 100.0f;
                chamber.configure(values, false);
            }
            const auto input = static_cast<float>(0.12 * std::sin(2.0 * std::numbers::pi * 330.0 * frame / sampleRate));
            const auto actual = chamber.process({ input, -0.5f * input });
            for (std::size_t channel = 0; channel < actual.size(); ++channel)
                expect(std::isfinite(actual[channel]) && std::abs(actual[channel]) < 0.6f
                       && std::abs(actual[channel] - previous[channel]) < 0.065f,
                       "Chamber automation destabilized or interrupted the tail");
            previous = actual;
        }
    }
}

void cathedralReverbDsp()
{
    using namespace cyfrin;
    constexpr int rate = 48000;
    Cathedral cathedral;
    auto values = defaults();
    values[index(Param::cathedralMix)] = 100;
    values[index(Param::cathedralWidth)] = 100;
    values[index(Param::cathedralModulation)] = 0;
    constexpr Stereo firstReflection { 9.767f, 12.492f };
    for (const auto size : { 50.0f, 150.0f })
        for (const auto preDelay : { 0.0f, 180.0f })
        {
            values[index(Param::cathedralSize)] = size;
            values[index(Param::cathedralPreDelay)] = preDelay;
            const auto response = reverbImpulseResponse(cathedral, values, rate, rate / 4);
            for (std::size_t mic = 0; mic < firstReflection.size(); ++mic)
            {
                const auto first = std::find_if(response.begin(), response.end(), [mic](const auto& frame) { return frame[mic] > 0.0003f; });
                const auto expected = (preDelay + firstReflection[mic] * 0.01f * size) * 48.0f;
                expect(first != response.end() && std::abs(static_cast<float>(first - response.begin()) - expected) <= 1.0f,
                       "The cathedral microphone did not receive its expected first reflection");
            }
        }

    values[index(Param::cathedralSize)] = 100;
    values[index(Param::cathedralPreDelay)] = 0;
    values[index(Param::cathedralDecay)] = 0.60f;
    const auto shortTail = reverbImpulseResponse(cathedral, values, rate, 2 * rate);
    values[index(Param::cathedralDecay)] = 9.0f;
    const auto longTail = reverbImpulseResponse(cathedral, values, rate, 6 * rate);
    const auto sustainedEnergy = reverbEnergy(longTail, rate, 2 * rate);
    expect(sustainedEnergy > 1.0e-8 && sustainedEnergy > 100 * reverbEnergy(shortTail, rate, 2 * rate)
           && reverbEnergy(longTail, 5 * rate, 6 * rate) < 0.1 * sustainedEnergy,
           "Cathedral Decay did not lengthen the tail or the longest tail did not fade");

    values[index(Param::cathedralWidth)] = 0;
    const auto centered = reverbImpulseResponse(cathedral, values, rate, rate / 2);
    expect(std::all_of(centered.begin(), centered.end(), [](const Stereo& frame) { return frame[0] == frame[1]; }),
           "Zero cathedral Width did not center the wet signal");

    values[index(Param::cathedralWidth)] = 100;
    values[index(Param::cathedralModulation)] = 100;
    for (const auto sampleRate : { 22050.0, 48000.0, 192000.0 })
    {
        cathedral.prepare(sampleRate);
        values[index(Param::cathedralSize)] = 50;
        values[index(Param::cathedralPreDelay)] = 0;
        values[index(Param::cathedralDiffusion)] = 100;
        cathedral.configure(values, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.8 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 3 || frame == 2 * frames / 3)
            {
                const auto larger = frame == frames / 3;
                values[index(Param::cathedralSize)] = larger ? 150.0f : 50.0f;
                values[index(Param::cathedralPreDelay)] = larger ? 180.0f : 0.0f;
                values[index(Param::cathedralDiffusion)] = larger ? 0.0f : 100.0f;
                cathedral.configure(values, false);
            }
            const auto input = static_cast<float>(0.12 * std::sin(2.0 * std::numbers::pi * 330.0 * frame / sampleRate));
            const auto actual = cathedral.process({ input, -0.5f * input });
            for (std::size_t channel = 0; channel < actual.size(); ++channel)
                expect(std::isfinite(actual[channel]) && std::abs(actual[channel]) < 0.6f
                       && std::abs(actual[channel] - previous[channel]) < 0.065f,
                       "Cathedral automation destabilized or interrupted the tail");
            previous = actual;
        }
    }
}

void ambientReverbDsp()
{
    using namespace cyfrin;
    constexpr int rate = 48000;
    Ambient ambient;
    auto values = defaults();
    values[index(Param::ambientMix)] = 100;
    values[index(Param::ambientWidth)] = 100;
    values[index(Param::ambientModulation)] = 0;
    constexpr float firstArrival = 56.4f;
    for (const auto size : { 50.0f, 150.0f })
        for (const auto preDelay : { 0.0f, 200.0f })
        {
            values[index(Param::ambientSize)] = size;
            values[index(Param::ambientPreDelay)] = preDelay;
            const auto response = reverbImpulseResponse(ambient, values, rate, rate / 3);
            const auto first = std::find_if(response.begin(), response.end(), [](const auto& frame) { return frame[0] > 0.00001f; });
            const auto expected = (preDelay + firstArrival * 0.01f * size) * 48.0f;
            expect(first != response.end() && std::abs(static_cast<float>(first - response.begin()) - expected) <= 1.0f,
                   "Ambient Size or Pre-delay did not move the start of the wet signal");
        }

    values[index(Param::ambientSize)] = 100;
    values[index(Param::ambientPreDelay)] = 0;
    values[index(Param::ambientDecay)] = 0.90f;
    const auto shortTail = reverbImpulseResponse(ambient, values, rate, 2 * rate);
    values[index(Param::ambientDecay)] = 14.0f;
    const auto longTail = reverbImpulseResponse(ambient, values, rate, 9 * rate);
    expect(reverbEnergy(longTail, 11760, 14640) > 20 * reverbEnergy(longTail, 2640, 5520),
           "The ambient response did not build gradually");
    const auto sustainedEnergy = reverbEnergy(longTail, rate, 2 * rate);
    expect(sustainedEnergy > 1.0e-8 && sustainedEnergy > 20 * reverbEnergy(shortTail, rate, 2 * rate)
           && reverbEnergy(longTail, 8 * rate, 9 * rate) < 0.1 * sustainedEnergy,
           "Ambient Decay did not lengthen the tail or the longest tail did not fade");
    expect(std::any_of(longTail.begin(), longTail.end(), [](const Stereo& frame) { return std::abs(frame[0] - frame[1]) > 0.0005f; }),
           "The ambient tail did not have a stereo spread");

    values[index(Param::ambientWidth)] = 0;
    const auto centered = reverbImpulseResponse(ambient, values, rate, rate / 2);
    expect(std::all_of(centered.begin(), centered.end(), [](const Stereo& frame) { return frame[0] == frame[1]; }),
           "Zero ambient Width did not center the wet signal");

    values[index(Param::ambientWidth)] = 100;
    values[index(Param::ambientModulation)] = 100;
    for (const auto sampleRate : { 22050.0, 48000.0, 192000.0 })
    {
        ambient.prepare(sampleRate);
        values[index(Param::ambientSize)] = 150;
        values[index(Param::ambientPreDelay)] = 200;
        ambient.configure(values, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.9 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2)
            {
                values[index(Param::ambientSize)] = 50;
                values[index(Param::ambientPreDelay)] = 0;
                ambient.configure(values, false);
            }
            const auto input = static_cast<float>(0.12 * std::sin(2.0 * std::numbers::pi * 170.0 * frame / sampleRate));
            const auto actual = ambient.process({ input, -0.5f * input });
            for (std::size_t channel = 0; channel < actual.size(); ++channel)
                expect(std::isfinite(actual[channel]) && std::abs(actual[channel]) < 0.6f
                       && std::abs(actual[channel] - previous[channel]) < 0.065f,
                       "Ambient automation destabilized or interrupted the tail");
            previous = actual;
        }
    }
}

void shimmerReverbDsp()
{
    using namespace cyfrin;
    constexpr int rate = 48000;
    ShimmerReverb reverb;
    auto values = defaults();
    values[index(Param::shimmerReverbMix)] = 100;
    values[index(Param::shimmerReverbWidth)] = 100;
    values[index(Param::shimmerReverbPreDelay)] = 0;
    values[index(Param::shimmerReverbModulation)] = 0;
    values[index(Param::shimmerReverbDecay)] = 1.5f;

    const auto spectrum = [&](float shimmer)
    {
        constexpr int warmup = rate * 2 / 5;
        constexpr int frames = rate * 4 / 5;
        constexpr std::array octaves { 125.0, 250.0, 500.0 };
        std::array<std::complex<double>, octaves.size()> sums {};
        reverb.prepare(rate);
        values[index(Param::shimmerReverbAmount)] = shimmer;
        reverb.configure(values, true);
        for (int frame = 0; frame < warmup + frames; ++frame)
        {
            const auto angle = 2.0 * std::numbers::pi * frame / rate;
            const auto source = static_cast<float>(0.2 * std::sin(angle * octaves.front()));
            const auto wet = reverb.process({ source, 0.8f * source });
            if (frame >= warmup)
                for (std::size_t i = 0; i < sums.size(); ++i)
                    sums[i] += static_cast<double>(wet[0]) * std::polar(1.0, -angle * octaves[i]);
        }
        std::array<double, octaves.size()> amplitudes;
        for (std::size_t i = 0; i < sums.size(); ++i)
            amplitudes[i] = 2.0 * std::abs(sums[i]) / frames;
        return amplitudes;
    };

    const auto clean = spectrum(0);
    const auto shimmer = spectrum(100);
    expect(clean[0] > 0.003 && shimmer[0] > 0.5 * clean[0],
           "The original pitch was lost from the shimmer reverb tail");
    expect(shimmer[1] > 0.003 && shimmer[1] > 10 * clean[1]
           && shimmer[2] > 0.0005 && shimmer[2] > 10 * clean[2],
           "The shimmer loop did not add the first and second octaves");

    values[index(Param::shimmerReverbDecay)] = 12;
    values[index(Param::shimmerReverbModulation)] = 100;
    for (const auto sampleRate : { 22050.0, 48000.0, 192000.0 })
    {
        reverb.prepare(sampleRate);
        values[index(Param::shimmerReverbSize)] = 150;
        values[index(Param::shimmerReverbPreDelay)] = 160;
        values[index(Param::shimmerReverbAmount)] = 100;
        reverb.configure(values, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.75 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 3 || frame == 2 * frames / 3)
            {
                const auto smaller = frame == frames / 3;
                values[index(Param::shimmerReverbSize)] = smaller ? 50.0f : 150.0f;
                values[index(Param::shimmerReverbPreDelay)] = smaller ? 0.0f : 160.0f;
                values[index(Param::shimmerReverbAmount)] = smaller ? 0.0f : 100.0f;
                reverb.configure(values, false);
            }
            const auto source = static_cast<float>(0.13 * std::sin(2.0 * std::numbers::pi * 125.0 * frame / sampleRate));
            const auto wet = reverb.process({ source, -0.3f * source });
            for (std::size_t channel = 0; channel < wet.size(); ++channel)
                expect(std::isfinite(wet[channel]) && std::abs(wet[channel]) < 0.6f
                       && std::abs(wet[channel] - previous[channel]) < 0.065f,
                       "Shimmer automation destabilized or interrupted the tail");
            previous = wet;
        }
    }
}

void reverseReverbDsp()
{
    using namespace cyfrin;
    constexpr int rate = 48000;
    ReverseReverb reverb;
    auto values = defaults();
    values[index(Param::reverseReverbMix)] = 100;
    values[index(Param::reverseReverbPreDelay)] = 0;
    values[index(Param::reverseReverbDecay)] = 0.60f;
    values[index(Param::reverseReverbModulation)] = 0;
    for (const auto milliseconds : { 400, 720, 1000 })
    {
        values[index(Param::reverseReverbLength)] = static_cast<float>(milliseconds);
        const auto halfWindow = milliseconds * rate / 2000;
        const auto response = reverbImpulseResponse(reverb, values, rate, 2 * halfWindow);
        expect(std::all_of(response.begin(), response.begin() + halfWindow, [](const Stereo& frame) { return frame == Stereo {}; }),
               "The reverse reverb leaked its forward response before the capture filled");
        const auto early = reverbEnergy(response, halfWindow, 3 * halfWindow / 2);
        const auto late = reverbEnergy(response, 3 * halfWindow / 2, 2 * halfWindow);
        expect(late > 1.0e-6 && late > 10 * early, "The reversed tail did not build toward its end");
        expect(std::any_of(response.begin(), response.end(), [](const Stereo& frame) { return std::abs(frame[0] - frame[1]) > 0.001f; }),
               "The reverse tail did not retain stereo separation");
    }
    values[index(Param::reverseReverbWidth)] = 0;
    const auto centered = reverbImpulseResponse(reverb, values, rate, rate);
    expect(std::all_of(centered.begin(), centered.end(), [](const Stereo& frame) { return frame[0] == frame[1]; }),
           "Zero reverse Width did not center the wet signal");

    values[index(Param::reverseReverbWidth)] = 100;
    values[index(Param::reverseReverbModulation)] = 100;
    values[index(Param::reverseReverbDecay)] = 4;
    for (const auto sampleRate : { 22050.0, 48000.0, 192000.0 })
    {
        reverb.prepare(sampleRate);
        values[index(Param::reverseReverbLength)] = 120;
        values[index(Param::reverseReverbPreDelay)] = 0;
        values[index(Param::reverseReverbSize)] = 50;
        reverb.configure(values, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.9 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 4 || frame == frames / 2)
            {
                const auto larger = frame == frames / 4;
                values[index(Param::reverseReverbLength)] = larger ? 1600.0f : 290.0f;
                values[index(Param::reverseReverbPreDelay)] = larger ? 120.0f : 0.0f;
                values[index(Param::reverseReverbSize)] = larger ? 150.0f : 50.0f;
                reverb.configure(values, false);
            }
            const auto source = static_cast<float>(0.12 * std::sin(2.0 * std::numbers::pi * 190.0 * frame / sampleRate));
            const auto wet = reverb.process({ source, -0.3f * source });
            for (std::size_t channel = 0; channel < wet.size(); ++channel)
                expect(std::isfinite(wet[channel]) && std::abs(wet[channel]) < 0.6f
                       && std::abs(wet[channel] - previous[channel]) < 0.065f,
                       "Live reverse reverb changes interrupted or destabilized the tail");
            previous = wet;
        }
    }
}

void convolutionReverbDsp()
{
    using namespace cyfrin;
    const auto firstLate = ConvolutionReverb::earlySamples;
    auto settings = defaults();
    settings[index(Param::convolutionReverbMix)] = 100;
    settings[index(Param::convolutionReverbPreDelay)] = 0;
    settings[index(Param::convolutionReverbDiffusion)] = 0;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        Wave impulse { rate, std::vector<float>(firstLate + 1), std::vector<float>(firstLate + 1) };
        impulse.left[firstLate - 1] = 0.75f;
        impulse.right[firstLate] = -0.5f;
        ConvolutionReverb reverb;
        reverb.prepare(rate, impulse);
        reverb.staggerPartitions(1, 2);
        reverb.configure(settings, true);
        const auto onset = firstLate + ConvolutionReverb::latency;
        for (std::size_t frame = 0; frame <= onset; ++frame)
        {
            const auto sample = frame == 0 ? 1.0f : 0.0f;
            const auto output = reverb.process({ sample, sample }, 1.0f);
            expect((frame < onset - 1 ? std::abs(output[0]) < 1.0e-6f : frame != onset - 1 || output[0] > 0.03f)
                   && (frame < onset ? std::abs(output[1]) < 1.0e-6f : output[1] < -0.02f),
                   "Convolution shifted a partition boundary or mixed the stereo IR channels");
        }
        reverb.reset();
        for (std::size_t frame = 0; frame < 2 * onset; ++frame)
            expect(reverb.process({}, 1.0f) == Stereo {}, "Convolution reset revived old spectral history");
    }

    constexpr unsigned rate = 48000;
    Wave spaced { rate, std::vector<float>(rate / 2), {} };
    spaced.left[0] = 0.5f;
    spaced.left[18000] = 0.5f;
    const auto response = [&](float decay, float preDelay)
    {
        settings[index(Param::convolutionReverbDecay)] = decay;
        settings[index(Param::convolutionReverbPreDelay)] = preDelay;
        ConvolutionReverb reverb;
        reverb.prepare(rate, spaced);
        reverb.configure(settings, true);
        std::vector<Stereo> result(rate / 2);
        for (std::size_t frame = 0; frame < result.size(); ++frame)
        {
            const auto pulse = frame == 0 ? 1.0f : 0.0f;
            result[frame] = reverb.process({ pulse, -pulse }, 1.0f);
        }
        return result;
    };
    const auto original = response(100, 0);
    const auto shorter = response(25, 0);
    const auto shifted = response(100, 50);
    const auto onset = ConvolutionReverb::latency;
    expect(original[onset][0] == shorter[onset][0] && original[onset][0] == -original[onset][1]
           && std::abs(original[onset][0] - shifted[onset + 2400][0]) < 1.0e-6f
           && reverbEnergy(shorter, 18000, 19000) * 500 < reverbEnergy(original, 18000, 19000),
           "Convolution Decay or Pre-delay changed the dry timing or initial reflection");

    const Wave stereo { 44100, { 0.0f, 1.0f, 0.0f }, { 0.0f, -0.5f, 0.0f } };
    const auto resampled = prepareStereoImpulse(stereo, rate, rate * 2);
    expect(resampled.rate == rate && resampled.left.size() == 4
           && resampled.right.size() == resampled.left.size(),
           "Reverb IR resampling changed the duration or channel count");
    for (std::size_t i = 0; i < resampled.left.size(); ++i)
        expect(resampled.left[i] == -2.0f * resampled.right[i], "Reverb IR resampling changed stereo balance");
    bool overLimit = false;
    try { (void) prepareStereoImpulse(stereo, rate, 3); }
    catch (const std::runtime_error&) { overLimit = true; }
    expect(overLimit, "Reverb IR resampling exceeded the response length limit");
}
} // namespace

void runReverbTests()
{
    roomReverbDsp();
    plateReverbDsp();
    springReverbDsp();
    chamberReverbDsp();
    cathedralReverbDsp();
    ambientReverbDsp();
    shimmerReverbDsp();
    reverseReverbDsp();
    convolutionReverbDsp();
}
} // namespace cyfrin::test
