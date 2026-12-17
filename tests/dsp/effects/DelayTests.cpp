#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <utility>

namespace cyfrin::test
{
namespace
{
void delayTiming()
{
    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::delayTime)] = 100;
    values[cyfrin::index(cyfrin::Param::delayMix)] = 50;
    values[cyfrin::index(cyfrin::Param::delayFeedback)] = 0;
    cyfrin::StereoEcho echo;
    echo.prepare(48000);
    echo.configure(values, 120, true);
    for (int i = 0; i <= 5620; ++i)
    {
        const auto input = i == 0 ? 1.0f : 0.0f;
        const auto output = echo.process({ input, input });
        const auto left = i == 0 || i == 4800 ? 0.5f : 0.0f;
        const auto right = i == 0 || i == 5616 ? 0.5f : 0.0f;
        expect(std::abs(output[0] - left) < 0.001f && std::abs(output[1] - right) < 0.001f, "Stereo delay time is incorrect");
    }
}

void bucketBrigadeDsp()
{
    using namespace cyfrin;
    constexpr int sampleRate = 48000;
    auto values = defaults();
    values[index(Param::bbdTime)] = 100;
    values[index(Param::bbdMix)] = 100;
    values[index(Param::bbdModulation)] = 0;
    values[index(Param::bbdFeedback)] = 0;
    BucketBrigadeDelay delay;
    const auto checkTap = [&](int onset, double bpm)
    {
        delay.prepare(sampleRate);
        delay.configure(values, bpm, true);
        for (int frame = 0; frame <= onset; ++frame)
        {
            const auto output = delay.process({ frame == 0 ? 0.1f : 0.0f, 0.0f });
            expect(output[1] == 0, "Bucket-brigade delay mixed the stereo channels");
            if (frame < onset - 1)
                expect(output[0] == 0, "The bucket-brigade delay tap arrived early");
            else if (frame == onset)
                expect(output[0] > 0.0008f, "The bucket-brigade delay missed its tap");
        }
    };
    checkTap(4800, 120);
    values[index(Param::bbdSync)] = 1;
    const std::array subdivisions { 24000, 12000, 18000, 8000 };
    for (std::size_t i = 0; i < subdivisions.size(); ++i)
    {
        values[index(Param::bbdDivision)] = static_cast<float>(i);
        checkTap(subdivisions[i], 120);
    }
    values[index(Param::bbdDivision)] = 0;
    checkTap(96000, 30);

    values[index(Param::bbdSync)] = 0;
    values[index(Param::bbdFeedback)] = 60;
    const auto repeatSpectrum = [&](int milliseconds)
    {
        delay.prepare(sampleRate);
        values[index(Param::bbdTime)] = static_cast<float>(milliseconds);
        delay.configure(values, 120, true);
        const auto frames = milliseconds * sampleRate / 1000;
        std::array<std::array<std::complex<double>, 2>, 2> repeats {};
        constexpr std::array frequencies { 500.0, 4000.0 };
        for (int frame = 0; frame < 3 * frames; ++frame)
        {
            const auto output = delay.process({ frame == 0 ? 0.05f : 0.0f, 0.0f });
            if (frame < frames)
                continue;
            auto& repeat = repeats[frame / frames - 1];
            for (std::size_t i = 0; i < frequencies.size(); ++i)
            {
                const auto phase = 2 * std::numbers::pi * frequencies[i] * (frame % frames) / sampleRate;
                repeat[i] += static_cast<double>(output[0]) * std::polar(1.0, phase);
            }
        }
        return std::array {
            std::array { std::abs(repeats[0][0]), std::abs(repeats[0][1]) },
            std::array { std::abs(repeats[1][0]), std::abs(repeats[1][1]) }
        };
    };
    const auto shortDelay = repeatSpectrum(100);
    const auto longDelay = repeatSpectrum(600);
    expect(shortDelay[0][1] > 0.02 && longDelay[0][1] < 0.3 * shortDelay[0][1],
           "A slower bucket-brigade clock did not narrow the first echo's bandwidth");
    expect(longDelay[1][0] > 0.01 && longDelay[1][0] < longDelay[0][0]
           && longDelay[1][1] / longDelay[1][0] < 0.3 * longDelay[0][1] / longDelay[0][0],
           "Bucket-brigade feedback did not produce a decaying, progressively darker echo");

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        delay.prepare(rate);
        values[index(Param::bbdTime)] = 35;
        values[index(Param::bbdFeedback)] = 75;
        values[index(Param::bbdModulation)] = 100;
        delay.configure(values, 120, true);
        const auto block = static_cast<int>(rate / 10);
        Stereo previous {};
        double separation = 0;
        for (int frame = 0; frame < 6 * block; ++frame)
        {
            if (frame == block || frame == block + block / 5 || frame == 3 * block)
            {
                values[index(Param::bbdTime)] = frame == block ? 720 : frame == 3 * block ? 35 : 80;
                delay.configure(values, 120, false);
            }
            const auto tone = static_cast<float>(0.24 * std::sin(2 * std::numbers::pi * 310 * frame / rate));
            const auto output = delay.process({ tone, tone });
            for (std::size_t channel = 0; channel < output.size(); ++channel)
                expect(std::isfinite(output[channel]) && std::abs(output[channel]) < 0.625f
                       && std::abs(output[channel] - previous[channel]) < 0.08f,
                       "A delay-time change created a discontinuity or unstable feedback");
            separation += std::abs(output[0] - output[1]);
            previous = output;
        }
        expect(separation > 5.0, "Delay modulation did not spread the echoes across the stereo field");
    }
}

void bucketBrigadeRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::bucketBrigade) && routing.insert(Slot::bucketBrigade2, Slot::bucketBrigade)
           && routing.splitBefore(Slot::bucketBrigade) && routing.moveToSection(Slot::bucketBrigade2, ChainSection::branchB),
           "The bucket-brigade delay copies could not occupy separate branches");
    const auto chain = routing.audioChain();
    const auto supported = slotMaskFor(bucketBrigadeSlotCount);
    expect(SignalRouting::decodeMembership(SignalRouting::encodeMembership(chain.included), supported) == chain.included
           && !SignalRouting::decodeMembership(SignalRouting::encodeMembership(chain.included), slotMaskFor(autoPanSlotCount))
           && SignalRouting::decodeMembership("68719476735", supported) == supported
           && !SignalRouting::decodeMembership("68719476736", supported), "The rack membership lost the delay slots");

    auto main = defaults();
    main[index(Param::output)] = 0;
    main[index(Param::bbdOn)] = 1;
    main[index(Param::bbdTime)] = 50;
    main[index(Param::bbdMix)] = 100;
    main[index(Param::bbdModulation)] = 0;
    main[index(Param::bbdFeedback)] = 0;
    auto copy = main;
    copy[index(Param::bbdSync)] = 1;
    copy[index(Param::bbdDivision)] = 1;
    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        main[index(Param::branchBlend)] = blend;
        std::array<float, 13000> signal {};
        signal[0] = 0.1f;
        engine.processRack(signal.data(), nullptr, signal.size(), chain.renderValues(main), chain.renderValues(copy, true),
                           chain.order, 120, false, chain.renderSection());
        const auto onset = Engine::latency + (blend == 0 ? 2400 : 12000);
        expect(std::all_of(signal.begin(), signal.begin() + onset, [](float value) { return value == 0; })
               && signal[onset] > 0.003f, "One delay copy inherited the other's timing");
    }
}

void tapeEchoDsp()
{
    using namespace cyfrin;
    constexpr int sampleRate = 48000;
    constexpr int tap = 4800;
    TapeEcho echo;
    auto values = defaults();
    values[index(Param::tapeTime)] = 100;
    values[index(Param::tapeMix)] = 100;
    values[index(Param::tapeWow)] = 0;
    values[index(Param::tapeFlutter)] = 0;
    values[index(Param::tapeFeedback)] = 0;
    const auto firstRepeat = [&](float drive, float level)
    {
        echo.prepare(sampleRate);
        values[index(Param::tapeDrive)] = drive;
        echo.configure(values, 120, true);
        float peak = 0;
        double sum = 0;
        for (int frame = 0; frame < 2 * tap; ++frame)
        {
            const auto output = echo.process({ frame == 0 ? level : 0.0f, 0 });
            expect(output[1] == 0, "Tape echo mixed the stereo channels");
            if (frame < tap)
                expect(output[0] == 0, "Tape echo arrived before the selected time");
            if (frame == tap)
                peak = output[0];
            sum += output[0];
        }
        expect(std::abs(sum) < 1.0e-5, "Tape playback did not filter DC out of the repeat");
        return peak;
    };
    expect(firstRepeat(100, 0.9f) < 0.4f * firstRepeat(0, 0.9f)
           && std::abs(firstRepeat(100, 0.005f) - firstRepeat(0, 0.005f)) < 1.0e-6f,
           "Tape Drive did not compress loud repeats while keeping small-signal gain");

    const auto checkTransport = [&](bool wow, double frequency, double depthMilliseconds, double width)
    {
        echo.prepare(sampleRate);
        values[index(Param::tapeDrive)] = 0;
        values[index(Param::tapeWow)] = wow ? 100.0f : 0.0f;
        values[index(Param::tapeFlutter)] = wow ? 0.0f : 100.0f;
        echo.configure(values, 120, true);
        constexpr int spacing = 3000;
        constexpr int window = 150;
        std::array<std::pair<float, int>, 12> peaks {};
        for (int frame = 0; frame < static_cast<int>(peaks.size()) * spacing + tap; ++frame)
        {
            const auto output = echo.process({ frame % spacing == 0 ? 0.15f : 0.0f, 0 });
            if (frame < tap - window)
                continue;
            const auto pulse = (frame - tap + window) / spacing;
            if (static_cast<std::size_t>(pulse) >= peaks.size() || std::abs(frame - tap - pulse * spacing) > window)
                continue;
            if (output[0] > peaks[pulse].first)
                peaks[pulse] = { output[0], frame };
        }
        for (std::size_t pulse = 0; pulse < peaks.size(); ++pulse)
        {
            const auto [peak, frame] = peaks[pulse];
            const auto angle = 2 * std::numbers::pi * frequency * frame / sampleRate - std::numbers::pi * width / 200;
            const auto expected = static_cast<double>(spacing * pulse + tap)
                                + sampleRate / 1000.0 * depthMilliseconds * std::sin(angle);
            expect(peak > 0.025f && std::abs(frame - expected) < 2.0, "Tape transport modulation moved the wrong tap");
        }
    };
    checkTransport(true, 0.58, 2.8, 15);
    checkTransport(false, 8.3, 0.24, 40);

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        echo.prepare(rate);
        values[index(Param::tapeTime)] = 50;
        values[index(Param::tapeFeedback)] = 75;
        values[index(Param::tapeWow)] = 100;
        values[index(Param::tapeFlutter)] = 100;
        echo.configure(values, 120, true);
        const auto block = static_cast<int>(rate / 10);
        Stereo previous {};
        double separation = 0;
        for (int frame = 0; frame < 5 * block; ++frame)
        {
            if (frame == block || frame == block + block / 5 || frame == 3 * block)
            {
                values[index(Param::tapeTime)] = frame == block ? 900 : frame == 3 * block ? 50 : 120;
                values[index(Param::tapeDrive)] = 100;
                echo.configure(values, 120, false);
            }
            const auto tone = static_cast<float>(0.28 * std::sin(2 * std::numbers::pi * 250 * frame / rate));
            const auto output = echo.process({ tone, tone });
            for (std::size_t channel = 0; channel < output.size(); ++channel)
                expect(std::isfinite(output[channel]) && std::abs(output[channel]) < 1.0f
                       && std::abs(output[channel] - previous[channel]) < 0.07f,
                       "Live tape delay changes produced a discontinuity or unstable feedback");
            separation += std::abs(output[0] - output[1]);
            previous = output;
        }
        expect(separation > 10, "Tape motion did not widen the stereo repeats");
    }
}

void tapeEchoRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::tapeEcho) && routing.insert(Slot::tapeEcho2, Slot::tapeEcho)
           && routing.splitBefore(Slot::tapeEcho) && routing.moveToSection(Slot::tapeEcho2, ChainSection::branchB),
           "Both tape echoes could not occupy separate branches");
    const auto chain = routing.audioChain();
    const auto membership = SignalRouting::encodeMembership(chain.included);
    const auto supported = slotMaskFor(tapeEchoSlotCount);
    expect(SignalRouting::decodeMembership(membership, supported) == chain.included
           && !SignalRouting::decodeMembership(membership, slotMaskFor(bucketBrigadeSlotCount))
           && SignalRouting::decodeMembership("274877906943", supported) == supported
           && !SignalRouting::decodeMembership("274877906944", supported), "The rack membership lost a tape delay slot");

    auto main = defaults();
    main[index(Param::output)] = 0;
    main[index(Param::tapeOn)] = 1;
    main[index(Param::tapeTime)] = 75;
    main[index(Param::tapeMix)] = 100;
    main[index(Param::tapeWow)] = 0;
    main[index(Param::tapeFlutter)] = 0;
    main[index(Param::tapeFeedback)] = 0;
    auto copy = main;
    copy[index(Param::tapeSync)] = 1;
    copy[index(Param::tapeDivision)] = 2;
    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        main[index(Param::branchBlend)] = blend;
        std::array<float, 18500> signal {};
        signal[0] = 0.1f;
        engine.processRack(signal.data(), nullptr, signal.size(), chain.renderValues(main), chain.renderValues(copy, true),
                           chain.order, 120, false, chain.renderSection());
        const auto onset = Engine::latency + (blend == 0 ? 3600 : 18000);
        expect(std::all_of(signal.begin(), signal.begin() + onset, [](float value) { return value == 0; })
               && signal[onset] > 0.04f, "The two tape echo slots did not retain separate clock settings");
    }
}

/// Verify alternating and paired stereo taps, dry passthrough, and timing automation.
void pingPongDsp()
{
    using namespace cyfrin;
    constexpr int sampleRate = 48000;
    constexpr int tap = 3840;
    PingPongDelay delay;
    auto values = defaults();
    values[index(Param::pingPongTime)] = 80;
    values[index(Param::pingPongFeedback)] = 60;
    values[index(Param::pingPongMix)] = 100;
    const auto repeatGain = 0.6f * lowpassCoefficient(6400, sampleRate);
    for (const auto firstSide : { 0u, 1u })
    {
        delay.prepare(sampleRate);
        values[index(Param::pingPongStart)] = static_cast<float>(firstSide);
        delay.configure(values, 120, true);
        for (int frame = 0; frame <= 5 * tap; ++frame)
        {
            const auto echo = delay.process(frame == 0 ? Stereo { 0.6f, 0.2f } : Stereo {});
            if (frame < tap)
                expect(echo == Stereo {}, "Ping-pong echo arrived before the selected time");
            else if (frame % tap == 0)
            {
                const auto repeat = static_cast<unsigned>(frame / tap - 1);
                const auto side = (firstSide + repeat) % 2;
                const auto expected = 0.4f * std::pow(repeatGain, static_cast<float>(repeat));
                expect(std::abs(echo[side] - expected) < 1.0e-6f && std::abs(echo[1 - side]) < 1.0e-6f,
                       "Ping-pong repeats did not alternate from the selected starting side");
            }
        }
    }

    values[index(Param::pingPongMix)] = 0;
    delay.configure(values, 120, true);
    expect(delay.process({ -0.2f, 0.4f }) == Stereo { -0.2f, 0.4f }, "Ping-pong delay changed the dry stereo signal");

    values[index(Param::pingPongPairs)] = 1;
    values[index(Param::pingPongMix)] = 100;
    for (const auto firstSide : { 0u, 1u })
    {
        delay.prepare(sampleRate);
        values[index(Param::pingPongStart)] = static_cast<float>(firstSide);
        delay.configure(values, 120, true);
        std::array<float, 4> peaks {};
        for (int frame = 0; frame <= 4 * tap; ++frame)
        {
            const auto echo = delay.process(frame == 0 ? Stereo { 0.4f, 0.4f } : Stereo {});
            if (frame == 0 || frame % tap != 0)
                continue;
            const auto repeat = static_cast<std::size_t>(frame / tap - 1);
            const auto side = (firstSide + repeat) % 2;
            peaks[repeat] = echo[side];
            expect(std::abs(echo[1 - side]) < 1.0e-6f, "A paired echo arrived on the wrong side");
        }
        expect(peaks[0] > 0.05f && peaks[2] > 0.01f && peaks[2] < 0.6f * peaks[0]
               && std::abs(peaks[0] - peaks[1]) < 1.0e-6f && std::abs(peaks[2] - peaks[3]) < 1.0e-6f,
               "Paired echoes did not keep equal levels within each pair and decay between pairs");
    }
    values[index(Param::pingPongDottedQuarter)] = 1;
    values[index(Param::pingPongDivision)] = 1;
    values[index(Param::pingPongStart)] = 0;
    values[index(Param::pingPongFeedback)] = 0;
    // Check both taps at the longest synchronized interval and preserve the free-time setting.
    const auto checkPair = [&](double bpm, bool synced, int firstTap)
    {
        values[index(Param::pingPongSync)] = synced ? 1.0f : 0.0f;
        delay.prepare(sampleRate);
        delay.configure(values, bpm, true);
        std::array<int, 2> arrivals {};
        for (int frame = 0; frame <= 2 * firstTap; ++frame)
        {
            const auto output = delay.process(frame == 0 ? Stereo { 0.4f, 0.4f } : Stereo {});
            for (std::size_t channel = 0; channel < output.size(); ++channel)
                if (arrivals[channel] == 0 && output[channel] > 0.03f)
                    arrivals[channel] = frame;
        }
        expect(arrivals == std::array { firstTap, 2 * firstTap }, "Crosswind missed its paired sync or free-time taps");
    };
    checkPair(120, true, 3 * sampleRate / 4);
    checkPair(30, true, 3 * sampleRate);
    checkPair(120, false, tap);
    values[index(Param::pingPongDottedQuarter)] = 0;
    values[index(Param::pingPongDivision)] = 0;
    values[index(Param::pingPongPairs)] = 0;
    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        delay.prepare(rate);
        values[index(Param::pingPongTime)] = 35;
        values[index(Param::pingPongFeedback)] = 78;
        values[index(Param::pingPongStart)] = 0;
        values[index(Param::pingPongMix)] = 100;
        delay.configure(values, 120, true);
        Stereo previous {};
        const auto block = static_cast<int>(rate / 10);
        for (int frame = 0; frame < block * 6; ++frame)
        {
            if (frame == block || frame == block + block / 5 || frame == 3 * block)
            {
                values[index(Param::pingPongTime)] = frame == block ? 1000 : frame == 3 * block ? 35 : 80;
                values[index(Param::pingPongStart)] = frame == block ? 1.0f : 0.0f;
                values[index(Param::pingPongPairs)] = frame == block + block / 5 ? 1.0f : 0.0f;
                delay.configure(values, 120, false);
            }
            const auto sample = static_cast<float>(0.2 * std::sin(2 * std::numbers::pi * 255 * frame / rate));
            const auto output = delay.process({ sample, sample });
            for (std::size_t channel = 0; channel < output.size(); ++channel)
                expect(std::isfinite(output[channel]) && std::abs(output[channel]) < 1.0f
                       && std::abs(output[channel] - previous[channel]) < 0.08f,
                       "Ping-pong timing or side automation created an unstable or discontinuous output");
            previous = output;
        }
    }
}

void pingPongRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::pingPong) && routing.insert(Slot::pingPong2, Slot::pingPong)
           && routing.splitBefore(Slot::pingPong) && routing.moveToSection(Slot::pingPong2, ChainSection::branchB),
           "Both ping-pong pedals could not occupy separate branches");
    const auto chain = routing.audioChain();
    const auto membership = SignalRouting::encodeMembership(chain.included);
    const auto supported = slotMaskFor(pingPongSlotCount);
    expect(SignalRouting::decodeMembership(membership, supported) == chain.included
           && !SignalRouting::decodeMembership(membership, slotMaskFor(tapeEchoSlotCount))
           && SignalRouting::decodeMembership("1099511627775", supported) == supported
           && !SignalRouting::decodeMembership("1099511627776", supported), "The rack membership lost a ping-pong slot");

    auto main = defaults();
    main[index(Param::output)] = 0;
    main[index(Param::pingPongOn)] = 1;
    main[index(Param::pingPongTime)] = 60;
    main[index(Param::pingPongMix)] = 100;
    auto copy = main;
    copy[index(Param::pingPongSync)] = 1;
    copy[index(Param::pingPongDivision)] = 1;
    copy[index(Param::pingPongStart)] = 1;
    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        main[index(Param::branchBlend)] = blend;
        std::array<float, 12600> left {}, right {};
        left[0] = right[0] = 0.2f;
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(main), chain.renderValues(copy, true),
                           chain.order, 120, false, chain.renderSection());
        const auto onset = Engine::latency + (blend == 0 ? 2880 : 12000);
        const auto& first = blend == 0 ? left : right;
        const auto& other = blend == 0 ? right : left;
        expect(std::all_of(first.begin(), first.begin() + onset, [](float value) { return value == 0; })
               && std::abs(first[onset] - 0.2f) < 1.0e-6f && other[onset] == 0,
               "The two ping-pong slots did not retain separate times and starting sides");
    }
}

void reverseDelayDsp()
{
    using namespace cyfrin;
    constexpr int half = 2400;
    ReverseDelay delay;
    auto values = defaults();
    values[index(Param::reverseTime)] = 100;
    values[index(Param::reverseFeedback)] = 0;
    values[index(Param::reverseMix)] = 100;
    delay.prepare(48000);
    delay.configure(values, 120, true);
    const auto ramp = [](int frame) { return 0.10f + 0.20f * static_cast<float>(frame) / static_cast<float>(half); };
    for (int frame = 0; frame < 2 * half; ++frame)
    {
        const auto source = frame < half ? Stereo { ramp(frame), -0.5f * ramp(frame) } : Stereo {};
        const auto result = delay.process(source);
        if (frame < half)
        {
            expect(result == Stereo {}, "Reverse delay played an incomplete window");
            continue;
        }
        const auto phase = frame - half;
        const auto x = static_cast<float>(phase) / static_cast<float>(half);
        const auto reversed = ramp(half - 1 - phase) * (x * x * (3.0f - 2.0f * x));
        expect(std::abs(result[0] - reversed) < 1.0e-6f && std::abs(result[1] + 0.5f * reversed) < 1.0e-6f,
               "Reverse delay did not play the captured window backward in stereo");
    }

    delay.reset();
    constexpr Stereo constant { 0.2f, -0.12f };
    for (int frame = 0; frame < 6 * half; ++frame)
    {
        const auto result = delay.process(constant);
        if (frame >= 3 * half)
            expect(result == constant, "Reverse windows did not maintain unity level through their overlap");
    }

    delay.prepare(48000);
    values[index(Param::reverseSync)] = 1;
    values[index(Param::reverseDivision)] = 2;
    delay.configure(values, 120, true);
    for (int frame = 0; frame <= 18000; ++frame)
    {
        const auto result = delay.process({ frame == 0 ? 0.25f : 0.0f, 0.0f });
        expect(result[1] == 0 && (frame == 17999 ? result[0] > 0.249f : result[0] == 0),
               "The reverse window did not follow the dotted-eighth subdivision");
    }

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        delay.prepare(rate);
        values[index(Param::reverseSync)] = 0;
        values[index(Param::reverseTime)] = 60;
        values[index(Param::reverseFeedback)] = 74;
        delay.configure(values, 120, true);
        Stereo previous {};
        const auto block = static_cast<int>(rate / 10);
        for (int frame = 0; frame < 6 * block; ++frame)
        {
            if (frame == block || frame == block + block / 5 || frame == 3 * block)
            {
                values[index(Param::reverseTime)] = frame == block ? 1200 : frame == 3 * block ? 60 : 175;
                delay.configure(values, 120, false);
            }
            const auto tone = static_cast<float>(0.18 * std::sin(2 * std::numbers::pi * 370 * frame / rate));
            const auto output = delay.process({ tone, -tone });
            expect(std::isfinite(output[0]) && output[1] == -output[0] && std::abs(output[0]) < 0.8f
                   && std::abs(output[0] - previous[0]) < 0.10f,
                   "Changing a reverse window caused a discontinuity or unstable feedback");
            previous = output;
        }
    }
}

void reverseDelayRack()
{
    using namespace cyfrin;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, 0 });
    expect(routing.insert(Slot::reverseDelay) && routing.insert(Slot::reverseDelay2, Slot::reverseDelay)
           && routing.splitBefore(Slot::reverseDelay) && routing.moveToSection(Slot::reverseDelay2, ChainSection::branchB),
           "Reverse delay copies could not occupy separate branches");
    const auto playback = routing.audioPlayback();
    const auto membership = SignalRouting::encodeMembership(playback.chain.included);
    expect(SignalRouting::decodeMembership(membership, allSlots) == playback.chain.included
           && !SignalRouting::decodeMembership(membership, slotMaskFor(pingPongSlotCount))
           && SignalRouting::decodeMembership("4398046511103", slotMaskFor(reverseDelaySlotCount))
               == slotMaskFor(reverseDelaySlotCount)
           && !SignalRouting::decodeMembership("4398046511104", slotMaskFor(reverseDelaySlotCount)),
           "The rack membership lost a reverse delay slot");

    auto main = defaults();
    main[index(Param::output)] = 0;
    main[index(Param::reverseOn)] = 1;
    main[index(Param::reverseTime)] = 80;
    main[index(Param::reverseMix)] = 50;
    main[index(Param::reverseFeedback)] = 0;
    auto copy = main;
    copy[index(Param::reverseSync)] = 1;
    copy[index(Param::reverseDivision)] = 1;
    for (const auto blend : { 0.0f, 100.0f })
    {
        Engine engine;
        engine.prepare(48000);
        main[index(Param::branchBlend)] = blend;
        std::array<float, 12400> signal {};
        signal[0] = 0.25f;
        engine.processRack(signal.data(), nullptr, signal.size(), main, copy, playback, 120, false);
        expect(signal[Engine::latency] == 0.125f, "The reverse slot changed dry latency");
        const auto firstEcho = std::find_if(signal.begin() + Engine::latency + 1, signal.end(),
                                            [](float sample) { return std::abs(sample) > 0.05f; });
        const auto windowLength = blend == 0 ? 3840 : 12000;
        expect(firstEcho != signal.end() &&
               std::abs((firstEcho - signal.begin()) - windowLength) <= static_cast<int>(Engine::latency) + 1,
               "The two reverse slots did not retain independent window lengths");
    }
}
} // namespace

/// Run the delay family regressions for repeat timing, stability, and stereo behavior.
void runDelayTests()
{
    delayTiming();
    bucketBrigadeDsp();
    bucketBrigadeRack();
    tapeEchoDsp();
    tapeEchoRack();
    pingPongDsp();
    pingPongRack();
    reverseDelayDsp();
    reverseDelayRack();
}
} // namespace cyfrin::test
