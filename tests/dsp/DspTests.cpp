#include "core/dsp/Convolver.h"
#include "features/presets/EffectPreset.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "core/serialization/Wave.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <thread>
#include <vector>

namespace
{
void expect(bool expression, const char* message)
{
    if (!expression)
        throw std::runtime_error(message);
}
void convolver()
{
    std::vector<float> ir(300);
    ir[0] = 0.5f;
    ir[127] = -0.15f;
    ir[128] = 0.3f;
    ir[278] = 0.11f;
    cyfrin::Convolver convolution;
    convolution.prepare(ir);
    for (std::size_t i = 0; i < 700; ++i)
    {
        const auto offset = i >= convolution.partitionSize ? i - convolution.partitionSize : ir.size();
        const auto required = offset < ir.size() ? ir[offset] : 0.0f;
        expect(std::abs(convolution.process(i == 0 ? 1.0f : 0.0f) - required) < 1.0e-5f, "FFT convolution differs from impulse");
    }
}
void bypassAndMeters()
{
    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::bypass)] = 1;
    std::array<float, 2048> left {}, right {};
    left[0] = right[0] = 0.5f;
    left[12] = std::numeric_limits<float>::infinity();
    right[13] = std::numeric_limits<float>::quiet_NaN();
    cyfrin::Engine engine;
    engine.prepare(48000);
    engine.process(left.data(), right.data(), 32, values);
    expect(std::abs(engine.meters().inputPeak - 0.5f) < 1e-6f, "Input peak is incorrect");
    engine.process(left.data() + 32, right.data() + 32, left.size() - 32, values);
    expect(left == right, "Mono-expanded bypass must have equal channels");
    expect(left[cyfrin::Engine::latency] == 0.5f, "Bypass does not honor reported latency");
    left[cyfrin::Engine::latency] = 0;
    expect(std::all_of(left.begin(), left.end(), [](float sample) { return sample == 0; }), "Bypass added a spurious sample");
}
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

void multiTapDelayDsp()
{
    using namespace cyfrin;
    constexpr double rate = 48000;
    MultiTapDelay delay;
    delay.prepare(rate);
    auto values = defaults();
    values[index(Param::multiTapTime)] = 400;
    values[index(Param::multiTapFeedback)] = 0;
    values[index(Param::multiTapMix)] = 100;
    constexpr std::array gain { 0.40f, 0.30f, 0.18f, 0.12f };

    for (const auto width : { 0.0f, 100.0f })
    {
        delay.reset();
        values[index(Param::multiTapSpread)] = width;
        delay.configure(values, 120, true);
        constexpr std::array positions { 7200, 9600, 14400, 19200 };
        constexpr std::array fullLeft { 1.0f, 0.0f, 1.0f, 0.35f };
        constexpr std::array fullRight { 0.0f, 1.0f, 0.35f, 1.0f };
        std::size_t tap = 0;
        for (int frame = 0; frame <= positions.back() + 32; ++frame)
        {
            const auto result = delay.process(frame == 0 ? Stereo { 0.5f, -0.25f } : Stereo {});
            Stereo expected {};
            if (tap < positions.size() && frame == positions[tap])
            {
                expected = { 0.5f * gain[tap] * (width > 0.0f ? fullLeft[tap] : 1.0f),
                             -0.25f * gain[tap] * (width > 0.0f ? fullRight[tap] : 1.0f) };
                ++tap;
            }
            expect(std::abs(result[0] - expected[0]) < 1.0e-6f && std::abs(result[1] - expected[1]) < 1.0e-6f,
                   "The multi-tap delay timing, stereo isolation or spread was incorrect");
        }
    }

    constexpr std::array syncedLastTaps { 24000, 12000, 18000, 8000 };
    values[index(Param::multiTapSync)] = 1;
    values[index(Param::multiTapSpread)] = 0;
    values[index(Param::multiTapFeedback)] = 75;
    for (std::size_t division = 0; division < syncedLastTaps.size(); ++division)
    {
        delay.reset();
        values[index(Param::multiTapDivision)] = static_cast<float>(division);
        delay.configure(values, 120, true);
        const auto finalTap = syncedLastTaps[division];
        const auto firstRegeneratedTap = finalTap + 3 * finalTap / 8;
        for (int frame = 0; frame <= firstRegeneratedTap; ++frame)
        {
            const auto result = delay.process(frame == 0 ? Stereo { 0.5f, 0 } : Stereo {});
            expect(result[1] == 0, "The multi-tap feedback leaked into the other channel");
            if (frame == finalTap)
                expect(std::abs(result[0] - 0.5f * gain.back()) < 1.0e-5f,
                       "The final tap did not follow the synced beat division");
            if (frame > finalTap + 2 && frame < firstRegeneratedTap - 2)
                expect(std::abs(result[0]) < 1.0e-6f, "An earlier tap regenerated before the end of the pattern");
            if (frame == firstRegeneratedTap)
                expect(result[0] > 0.05f && result[0] < 0.15f, "The final tap did not regenerate the pattern");
        }
    }

    for (const auto sampleRate : { 22050.0, rate, 192000.0 })
    {
        delay.prepare(sampleRate);
        values[index(Param::multiTapSync)] = 0;
        values[index(Param::multiTapTime)] = 50;
        delay.configure(values, 120, true);
        Stereo previous {};
        const auto frames = static_cast<int>(sampleRate * 0.4);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2 || frame == frames / 2 + 32)
            {
                values[index(Param::multiTapTime)] = frame == frames / 2 ? 1500.0f : 73.0f;
                delay.configure(values, 120, false);
            }
            const auto signal = static_cast<float>(0.1 * std::sin(2 * std::numbers::pi * 170 * frame / sampleRate));
            const auto result = delay.process({ signal, -signal });
            expect(std::isfinite(result[0]) && std::abs(result[0]) < 0.41f
                   && std::abs(result[0] - previous[0]) < 0.025f && std::abs(result[0] + result[1]) < 1.0e-6f,
                   "A live multi-tap time change was unstable or discontinuous");
            previous = result;
        }
    }
}

void duckingDelayDsp()
{
    using namespace cyfrin;
    constexpr double rate = 48000;
    std::array<DuckingDelay, 3> delays;
    auto values = defaults();
    values[index(Param::duckingTime)] = 400;
    values[index(Param::duckingFeedback)] = 75;
    values[index(Param::duckingMix)] = 50;
    constexpr std::array amounts { 0.0f, 100.0f, 100.0f };
    constexpr std::array releases { 60.0f, 60.0f, 800.0f };
    for (std::size_t i = 0; i < delays.size(); ++i)
    {
        delays[i].prepare(rate);
        values[index(Param::duckingAmount)] = amounts[i];
        values[index(Param::duckingRelease)] = releases[i];
        delays[i].configure(values, 120, true);
    }

    constexpr Stereo note { 0.25f, -0.125f };
    constexpr int noteEnd = 24000;
    constexpr int recoveryCheck = noteEnd + 9600;
    constexpr int restoreReturn = 50000;
    for (int frame = 0; frame < 60000; ++frame)
    {
        if (frame == restoreReturn)
        {
            values[index(Param::duckingAmount)] = 0;
            for (auto& delay : delays)
                delay.configure(values, 120, true);
        }

        const auto input = frame < noteEnd ? note : Stereo {};
        const auto open = delays[0].process(input);
        const auto fast = delays[1].process(input);
        const auto slow = delays[2].process(input);
        if (frame == 1000)
            expect(fast == Stereo { 0.125f, -0.0625f } && fast == open && slow == open,
                   "Ducking changed the dry signal before an echo could arrive");
        if (frame == 21000)
        {
            const auto wetLeft = fast[0] - 0.5f * note[0];
            const auto wetRight = fast[1] - 0.5f * note[1];
            expect(wetLeft > 0 && wetLeft < 0.25f * (open[0] - 0.5f * note[0])
                   && std::abs(wetLeft + 2.0f * wetRight) < 1.0e-6f && fast == slow,
                   "The delay did not duck both echoes together while the guitar was playing");
        }
        if (frame == recoveryCheck)
            expect(open[0] > 0.1f && fast[0] > 0.75f * open[0] && slow[0] < 0.4f * open[0],
                   "Release did not control how quickly the echoes returned after the note");
        if (frame >= restoreReturn)
            expect(fast == open && slow == open, "Ducking changed the captured feedback history");
    }

    auto& synced = delays.front();
    synced.reset();
    values[index(Param::duckingSync)] = 1;
    values[index(Param::duckingFeedback)] = 0;
    values[index(Param::duckingMix)] = 100;
    synced.configure(values, 30, true);
    for (int frame = 0; frame <= 96000; ++frame)
    {
        const auto result = synced.process(frame == 0 ? Stereo { 0.25f, 0 } : Stereo {});
        expect(result == (frame == 96000 ? Stereo { 0.25f, 0 } : Stereo {}),
               "Ducking Delay did not follow the two-second sync tap or lost stereo separation");
    }
}

void modulatedDelayDsp()
{
    using namespace cyfrin;
    constexpr double rate = 48000;
    const auto source = [](double seconds, std::size_t channel)
    {
        const auto frequency = channel == 0 ? 117.0 : 173.0;
        return static_cast<float>(0.2 * std::sin(2.0 * std::numbers::pi * frequency * seconds));
    };

    ModulatedDelay delay;
    auto values = defaults();
    values[index(Param::modDelaySync)] = 1;
    values[index(Param::modDelayDivision)] = 1;
    values[index(Param::modDelayMix)] = 100;
    values[index(Param::modDelayFeedback)] = 0;
    for (const auto [speed, depth] : { std::pair { 1.0f, 0.0f }, std::pair { 1.0f, 100.0f }, std::pair { 2.5f, 100.0f } })
    {
        delay.prepare(rate);
        values[index(Param::modDelayRate)] = speed;
        values[index(Param::modDelayDepth)] = depth;
        delay.configure(values, 120, true);
        for (int frame = 0; frame < 50000; ++frame)
        {
            const auto time = frame / rate;
            const auto actual = delay.process({ source(time, 0), source(time, 1) });
            if (frame >= 12500 && frame % 499 == 0)
            {
                const auto excursion = 0.006 * (depth / 100.0) * std::cos(2.0 * std::numbers::pi * speed * time);
                expect(std::abs(actual[0] - source(time - 0.25 + excursion, 0)) < 0.0004f
                       && std::abs(actual[1] - source(time - 0.25 - excursion, 1)) < 0.0004f,
                       "The stereo sweep did not follow the selected rate, depth and synced delay");
            }
        }
    }

    delay.prepare(rate);
    values[index(Param::modDelayRate)] = 0.5f;
    values[index(Param::modDelayDivision)] = 0;
    delay.configure(values, 30, true);
    for (int frame = 0; frame <= 96288; ++frame)
    {
        const auto actual = delay.process(frame == 0 ? Stereo { 0.25f, -0.125f } : Stereo {});
        // The impulse reaches each tap slightly off its exact sweep extremum.
        if (frame == 95712)
            expect(actual[0] > 0.245f && actual[1] == 0.0f, "The left delay did not reach the short end of its sweep");
        if (frame == 96288)
            expect(actual[0] == 0.0f && actual[1] < -0.122f, "The right delay did not reach the long end of its sweep");
    }

    values[index(Param::modDelaySync)] = 0;
    values[index(Param::modDelayFeedback)] = 75;
    for (const auto sampleRate : { 22050.0, rate, 192000.0 })
    {
        delay.prepare(sampleRate);
        values[index(Param::modDelayTime)] = 35;
        values[index(Param::modDelayDepth)] = 0;
        values[index(Param::modDelayRate)] = 0.1f;
        delay.configure(values, 120, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.4 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2 || frame == frames / 2 + 32)
            {
                values[index(Param::modDelayTime)] = frame == frames / 2 ? 1400.0f : 80.0f;
                values[index(Param::modDelayRate)] = 3;
                values[index(Param::modDelayDepth)] = 100;
                delay.configure(values, 120, false);
            }
            const auto actual = delay.process({ 0.5f * source(frame / sampleRate, 0), 0.0f });
            expect(std::isfinite(actual[0]) && std::abs(actual[0]) < 0.41f
                   && std::abs(actual[0] - previous[0]) < 0.03f && actual[1] == 0.0f,
                   "Live modulation changes were unstable, discontinuous or leaked into the other channel");
            previous = actual;
        }
    }
}

void shimmerDelayDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::shimmerTime)] = 60;
    values[index(Param::shimmerFeedback)] = 0;
    values[index(Param::shimmerMix)] = 100;
    ShimmerDelay delay;
    constexpr std::array frequencies { 125.0, 187.5 };
    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        for (const auto amount : { 50.0f, 100.0f })
        {
            delay.prepare(rate);
            values[index(Param::shimmerAmount)] = amount;
            delay.configure(values, 120, true);
            std::array<std::complex<double>, 2> original {}, octave {}, crossed {};
            const auto frames = static_cast<int>(rate * 0.8);
            const auto warmup = static_cast<int>(rate * 0.2);
            for (int frame = 0; frame < warmup + frames; ++frame)
            {
                const auto angle = 2.0 * std::numbers::pi * frame / rate;
                const auto left = angle * frequencies[0];
                const auto right = angle * frequencies[1];
                const auto output = delay.process({ static_cast<float>(0.2 * std::sin(left)),
                                                    static_cast<float>(0.2 * std::sin(right)) });
                if (frame >= warmup)
                    for (std::size_t channel = 0; channel < output.size(); ++channel)
                    {
                        const auto sample = static_cast<double>(output[channel]);
                        original[channel] += sample * std::polar(1.0, -angle * frequencies[channel]);
                        octave[channel] += sample * std::polar(1.0, -2.0 * angle * frequencies[channel]);
                        crossed[channel] += sample * std::polar(1.0, -2.0 * angle * frequencies[1 - channel]);
                    }
            }
            for (std::size_t channel = 0; channel < octave.size(); ++channel)
            {
                const auto originalGain = 2.0 * std::abs(original[channel]) / frames;
                const auto expectedGain = 0.2 * (1.0 - 0.01 * amount);
                expect(std::abs(originalGain - expectedGain) < 0.005
                       && 2.0 * std::abs(octave[channel]) / frames > 0.0016 * amount
                       && 2.0 * std::abs(crossed[channel]) / frames < 0.005,
                       "Shimmer did not blend the octave-up voice independently for each stereo channel");
            }
        }

        delay.prepare(rate);
        values[index(Param::shimmerAmount)] = 100;
        values[index(Param::shimmerFeedback)] = 75;
        values[index(Param::shimmerTime)] = 60;
        delay.configure(values, 120, true);
        float previous = 0;
        const auto frames = static_cast<int>(rate * 0.4);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2 || frame == frames / 2 + 32)
            {
                values[index(Param::shimmerTime)] = frame == frames / 2 ? 1500.0f : 90.0f;
                values[index(Param::shimmerAmount)] = frame == frames / 2 ? 50.0f : 100.0f;
                delay.configure(values, 120, false);
            }
            const auto input = static_cast<float>(0.10 * std::sin(2.0 * std::numbers::pi * 125.0 * frame / rate));
            const auto actual = delay.process({ input, 0.0f });
            expect(std::isfinite(actual[0]) && std::abs(actual[0]) < 0.41f && actual[1] == 0.0f
                   && std::abs(actual[0] - previous) < 0.032f, "Shimmer automation interrupted or destabilized the echoes");
            previous = actual[0];
        }
        values[index(Param::shimmerFeedback)] = 0;
        values[index(Param::shimmerTime)] = 60;
    }

    delay.prepare(48000);
    values[index(Param::shimmerAmount)] = 0;
    values[index(Param::shimmerSync)] = 1;
    delay.configure(values, 30, true);
    for (int frame = 0; frame <= 96000; ++frame)
    {
        const auto actual = delay.process(frame == 0 ? Stereo { 0.25f, 0.0f } : Stereo {});
        expect(actual == (frame == 96000 ? Stereo { 0.25f, 0.0f } : Stereo {}),
               "Zero shimmer did not preserve the unshifted, synced echo");
    }
}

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

void parametricEqResponse()
{
    using namespace cyfrin;
    struct Settings { float frequency, gain, q; };
    constexpr std::array settings { Settings { 60.0f, 18.0f, 6.0f }, Settings { 1200.0f, -12.0f, 0.8f },
                                   Settings { 10000.0f, 10.0f, 0.3f } };
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        for (const auto [frequency, gain, q] : settings)
        {
            Equalizer equalizer;
            equalizer.prepare(rate);
            auto values = defaults();
            values[index(Param::eqFrequency)] = frequency;
            values[index(Param::eqGain)] = gain;
            values[index(Param::eqQ)] = q;
            equalizer.configure(values, true);
            const auto coefficients = PeakingFilter::design(rate, frequency, q, gain);
            const std::array probes { 0.75 * frequency, static_cast<double>(frequency),
                                      std::min(1.3 * frequency, 0.48 * rate) };
            std::array<std::complex<double>, probes.size()> turns {}, response {}, rotation {};
            rotation.fill(1.0);
            for (std::size_t i = 0; i < probes.size(); ++i)
                turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
            for (unsigned frame = 0; frame < rate; ++frame)
            {
                const auto sample = equalizer.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    response[i] += rotation[i] * static_cast<double>(sample[0]);
                    rotation[i] *= turns[i];
                }
            }
            for (std::size_t i = 0; i < probes.size(); ++i)
            {
                const auto plotted = coefficients.magnitudeDb(rate, probes[i]);
                const auto measured = 20.0 * std::log10(std::abs(response[i]));
                expect(std::isfinite(plotted) && std::abs(plotted - measured) < 0.15,
                       "Vector's frequency response disagreed with its rendered audio");
            }
        }
    }
    constexpr double rate = 48000.0;
    constexpr float centre = 1200.0f, gain = 12.0f;
    const auto wide = PeakingFilter::design(rate, centre, 0.3f, gain);
    const auto narrow = PeakingFilter::design(rate, centre, 6.0f, gain);
    expect(std::abs(wide.magnitudeDb(rate, centre) - narrow.magnitudeDb(rate, centre)) < 0.02
           && wide.magnitudeDb(rate, 1800.0) > narrow.magnitudeDb(rate, 1800.0) + 6.0,
           "Vector's graph did not narrow its response as Q increased");
}

template<class Equalizer>
void graphicEqualizerDsp()
{
    using namespace cyfrin;
    Equalizer equalizer;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto values = defaults();
        equalizer.prepare(rate);
        equalizer.configure(values, true);
        const Stereo input { 0.23f, -0.13f };
        for (int frame = 0; frame < 256; ++frame)
            expect(equalizer.process(input) == input, "The flat graphic EQ changed the signal");

        for (const auto band : Equalizer::bands)
        {
            if (!PeakingStage::supports(rate, band.frequency))
            {
                equalizer.prepare(rate);
                values[index(band.parameter)] = 12.0f;
                equalizer.configure(values, true);
                for (int frame = 0; frame < 256; ++frame)
                    expect(equalizer.process(input) == input, "An out-of-range graphic EQ band changed the signal");
                values[index(band.parameter)] = 0.0f;
                continue;
            }
            const auto turn = std::polar(1.0, -2.0 * std::numbers::pi * band.frequency / rate);
            const auto warpedFrequency = prewarpFrequency(rate, band.frequency);
            for (const auto gain : { -12.0f, 12.0f })
            {
                equalizer.prepare(rate);
                values[index(band.parameter)] = gain;
                equalizer.configure(values, true);
                auto rotation = std::complex<double> { 1.0 };
                std::complex<double> response {};
                const auto length = band.frequency < 100.0f ? rate / 3 : rate / 8;
                for (unsigned frame = 0; frame < length; ++frame)
                {
                    const auto sample = equalizer.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
                    expect(sample[1] == 0.0f, "A graphic EQ band leaked into the opposite channel");
                    response += rotation * static_cast<double>(sample[0]);
                    rotation *= turn;
                }
                const auto measured = 20.0 * std::log10(std::abs(response));
                const auto plotted = PeakingStage::response(rate, band.frequency, Equalizer::q, gain).magnitudeDb(warpedFrequency);
                expect(std::abs(measured - gain) < 0.08 && std::abs(measured - plotted) < 0.02,
                       "Graphic EQ centre gain or plotted response differs from its measured response");
            }
            values[index(band.parameter)] = 0.0f;
        }

        equalizer.prepare(rate);
        equalizer.configure(values, true);
        float previous = 0.0f;
        for (unsigned frame = 0; frame < rate / 4; ++frame)
        {
            if (frame == rate / 16 || frame == rate / 8)
            {
                for (const auto band : Equalizer::bands)
                    values[index(band.parameter)] = frame == rate / 16 ? 12.0f : -12.0f;
                equalizer.configure(values, false);
            }
            const auto sample = 0.04f * std::sin(static_cast<float>(2.0 * std::numbers::pi * 93.0 * frame / rate));
            const auto output = equalizer.process({ sample, -sample });
            expect(std::isfinite(output[0]) && std::abs(output[0]) < 0.8f
                   && std::abs(output[0] - previous) < 0.04f && output[0] == -output[1],
                   "Graphic EQ gain changes broke stereo symmetry or produced a discontinuity");
            previous = output[0];
        }
    }
}

void tenBandSampleRateChange()
{
    using namespace cyfrin;
    auto controls = defaults();
    controls[index(Param::tenBandEq16k)] = 12.0f;
    TenBandEqualizer equalizer;
    equalizer.prepare(32000.0);
    equalizer.configure(controls, true);
    const Stereo input { 1.0f, -0.5f };
    expect(equalizer.process(input) == input, "Ridgeline processed the 16 kHz band at Nyquist");
    equalizer.prepare(44100.0);
    equalizer.configure(controls, true);
    const auto output = equalizer.process(input);
    expect(output[0] > 1.2f && output[1] == -0.5f * output[0],
           "Ridgeline did not reapply the saved 16 kHz gain after a sample-rate change");
}

template<cyfrin::PassBand Pass, class Filter>
void passFilterDsp(cyfrin::Param cutoffParam, cyfrin::Param slopeParam)
{
    using namespace cyfrin;
    Filter filter;
    constexpr bool high = Pass == PassBand::high;
    const auto cutoffs = high ? std::array { 20.0f, 160.0f, 2000.0f } : std::array { 120.0f, 800.0f, 10000.0f };
    const std::array ratios = high ? std::array { 0.25, 0.5, 1.0, 4.0 } : std::array { 4.0, 2.0, 1.0, 0.25 };
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto values = defaults();
        for (const auto cutoff : cutoffs)
        {
            values[index(cutoffParam)] = cutoff;
            // Probe octaves on the prewarped axis so the stopband remains below Nyquist.
            std::array<double, ratios.size()> probes {};
            for (std::size_t i = 0; i < probes.size(); ++i)
                probes[i] = std::atan(ratios[i] * prewarpFrequency(rate, cutoff)) * rate / std::numbers::pi;
            std::array<std::complex<double>, probes.size()> turns {};
            for (std::size_t i = 0; i < probes.size(); ++i)
                turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
            for (const auto steep : { false, true })
            {
                filter.prepare(rate);
                values[index(slopeParam)] = steep ? 1.0f : 0.0f;
                filter.configure(values, true);
                const auto plot = ButterworthResponse::design(rate, cutoff, steep, Pass);
                std::array<std::complex<double>, probes.size()> rotation {}, sums {};
                rotation.fill(1.0);
                for (unsigned frame = 0; frame < rate / 3; ++frame)
                {
                    const auto output = filter.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
                    expect(output[1] == 0.0f, "The pass filter leaked into the opposite channel");
                    for (std::size_t i = 0; i < probes.size(); ++i)
                    {
                        sums[i] += rotation[i] * static_cast<double>(output[0]);
                        rotation[i] *= turns[i];
                    }
                }
                std::array<double, probes.size()> measured {};
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    measured[i] = 20.0 * std::log10(std::abs(sums[i]));
                    const auto plotted = plot.magnitudeDb(prewarpFrequency(rate, probes[i]));
                    expect(std::abs(plotted - measured[i]) < 0.08, "The filter's plotted response differed from its impulse");
                }
                expect(std::abs(measured[2] + 3.0103) < 0.02 && std::abs(measured[3]) < 0.03,
                       "The filter did not reach its specified cutoff or unity passband");
                expect(std::abs((measured[1] - measured[0]) - ButterworthResponse::slopeDbPerOctave(steep)) < 0.32,
                       "The filter's measured stopband slope differed from its setting");
            }
        }

        values[index(cutoffParam)] = cutoffs.front();
        values[index(slopeParam)] = 0;
        filter.prepare(rate);
        filter.configure(values, true);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 2; ++frame)
        {
            if (frame == rate / 8 || frame == rate / 4)
            {
                values[index(cutoffParam)] = frame == rate / 8 ? cutoffs.back() : cutoffs.front();
                values[index(slopeParam)] = frame == rate / 8 ? 1.0f : 0.0f;
                filter.configure(values, false);
            }
            const auto sample = 0.13f * std::sin(static_cast<float>(2.0 * std::numbers::pi * 190.0 * frame / rate));
            const auto output = filter.process({ sample, -sample });
            expect(std::abs(output[0]) < 0.35f && std::abs(output[0] - previous[0]) < 0.03f
                   && output[0] == -output[1], "A filter cutoff or slope change was unstable or discontinuous");
            previous = output;
        }
        Stereo dc {};
        for (unsigned frame = 0; frame < rate / 3; ++frame)
            dc = filter.process({ 0.3f, -0.15f });
        const Stereo expected = high ? Stereo {} : Stereo { 0.3f, -0.15f };
        expect(std::abs(dc[0] - expected[0]) < 1.0e-6f && std::abs(dc[1] - expected[1]) < 1.0e-6f,
               "The filter's DC response differed from its passband");
    }
}

void wahDsp()
{
    using namespace cyfrin;
    Wah pedal;
    auto settings = defaults();
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        for (const auto position : { 0.0f, 50.0f, 100.0f })
        {
            pedal.prepare(rate);
            settings[index(Param::wahPosition)] = position;
            pedal.configure(settings, true);
            const auto response = WahResponse::design(rate, position);
            const auto expectedCentre = std::array { 350.0, std::sqrt(350.0 * 2200.0), 2200.0 }
                [static_cast<std::size_t>(position / 50.0f)];
            expect(std::abs(response.centreHz - expectedCentre) < 0.01, "Cinder's sweep endpoints or midpoint shifted");
            const std::array probes { expectedCentre * 0.5, expectedCentre, expectedCentre * 2.0 };
            std::array<std::complex<double>, probes.size()> turns {}, rotation {}, sums {};
            rotation.fill(1.0);
            for (std::size_t i = 0; i < probes.size(); ++i)
                turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
            for (unsigned frame = 0; frame < rate / 8; ++frame)
            {
                const auto sample = pedal.process({ 0.0f, frame == 0 ? 1.0f : 0.0f });
                expect(sample[0] == 0.0f, "Cinder leaked into the opposite channel");
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    sums[i] += rotation[i] * static_cast<double>(sample[1]);
                    rotation[i] *= turns[i];
                }
            }
            for (std::size_t i = 0; i < probes.size(); ++i)
            {
                const auto gain = 20.0 * std::log10(std::abs(sums[i]));
                expect(std::abs(gain - response.magnitudeDb(rate, probes[i])) < 0.03,
                       "Cinder's plotted response differed from its measured impulse response");
            }
            expect(std::abs(std::abs(sums[1]) - 1.25) < 0.001 && std::abs(sums[0]) < 0.26 && std::abs(sums[2]) < 0.26,
                   "Cinder's resonance or out-of-band rejection changed");
        }

        pedal.prepare(rate);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 2; ++frame)
        {
            if (frame % (rate / 40) == 0)
            {
                settings[index(Param::wahPosition)] = 100.0f - settings[index(Param::wahPosition)];
                pedal.configure(settings, false);
            }
            const auto sample = 0.1f * std::sin(static_cast<float>(2.0 * std::numbers::pi * 800.0 * frame / rate));
            const auto output = pedal.process({ sample, -sample });
            expect(std::abs(output[0]) < 0.22f && std::abs(output[0] - previous[0]) < 0.035f && output[0] == -output[1],
                   "Cinder's fast automation produced a discontinuity or unstable response");
            previous = output;
        }
        for (unsigned frame = 0; frame < rate / 8; ++frame)
            previous = pedal.process({ 0.3f, -0.15f });
        expect(std::abs(previous[0]) < 1.0e-6f && std::abs(previous[1]) < 1.0e-6f, "Cinder passed DC");
    }
}

void autoWahDsp()
{
    using namespace cyfrin;
    AutoWah pedal;
    AutoWah slower;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto settings = defaults();
        pedal.prepare(rate);
        const auto hold = [rate](AutoWah& effect, Stereo input, unsigned milliseconds)
        {
            Stereo output {};
            for (unsigned frame = 0; frame < rate * milliseconds / 1000; ++frame)
                output = effect.process(input);
            return output;
        };
        hold(pedal, {}, 50);
        expect(pedal.position() == 0.0f, "Glint opened in silence");
        hold(pedal, { 0.02f, 0.0f }, 300);
        const auto quiet = pedal.position();
        expect(quiet > 28.0f && quiet < 35.0f, "Glint sensitivity did not reflect a quiet pick");
        hold(pedal, { 0.3f, 0.0f }, 100);
        expect(pedal.position() > 99.0f, "Glint did not open for a strong pick");
        hold(pedal, {}, 1200);
        expect(pedal.position() < 0.2f, "Glint did not return to its heel after a note");

        pedal.prepare(rate);
        slower.prepare(rate);
        settings[index(Param::autoWahSensitivity)] = 50.0f;
        settings[index(Param::autoWahRange)] = 60.0f;
        settings[index(Param::autoWahAttack)] = 2.0f;
        settings[index(Param::autoWahRelease)] = 45.0f;
        pedal.configure(settings, true);
        settings[index(Param::autoWahAttack)] = 45.0f;
        settings[index(Param::autoWahRelease)] = 550.0f;
        slower.configure(settings, true);
        hold(pedal, { 0.1f, 0.0f }, 12);
        hold(slower, { 0.0f, 0.1f }, 12);
        expect(pedal.position() > slower.position() + 20.0f, "Glint attack did not change how fast the sweep opened");
        hold(pedal, { 0.1f, 0.0f }, 350);
        hold(slower, { 0.0f, 0.1f }, 350);
        expect(std::abs(pedal.position() - 60.0f) < 0.01f && std::abs(slower.position() - 60.0f) < 0.01f,
               "Glint exceeded Range or detected the left and right channels differently");
        hold(pedal, {}, 220);
        hold(slower, {}, 220);
        expect(pedal.position() < 3.0f && slower.position() > 50.0f,
               "Glint release did not change how fast the sweep closed");

        pedal.prepare(rate);
        slower.prepare(rate);
        settings = defaults();
        settings[index(Param::autoWahSensitivity)] = 0.0f;
        pedal.configure(settings, true);
        settings[index(Param::autoWahSensitivity)] = 100.0f;
        slower.configure(settings, true);
        hold(pedal, { 0.02f, 0.0f }, 300);
        hold(slower, { 0.02f, 0.0f }, 300);
        expect(pedal.position() < 5.0f && slower.position() > 99.0f, "Glint sensitivity did not change its opening level");

        pedal.prepare(rate);
        settings = defaults();
        settings[index(Param::autoWahRange)] = 50.0f;
        pedal.configure(settings, true);
        hold(pedal, { 0.3f, 0.0f }, 250);
        const auto response = WahResponse::design(rate, pedal.position());
        expect(std::abs(pedal.position() - 50.0f) < 0.01f, "Glint did not report the resonator position");
        double inSquare = 0.0, outSquare = 0.0;
        for (unsigned frame = 0; frame < rate / 4; ++frame)
        {
            const auto tone = 0.004f * static_cast<float>(std::sin(2.0 * std::numbers::pi * response.centreHz * frame / rate));
            const auto output = pedal.process({ 0.3f, tone });
            if (frame >= rate / 8)
            {
                inSquare += tone * tone;
                outSquare += output[1] * output[1];
            }
            expect(std::abs(output[0]) < 1.0e-6f, "Glint leaked audio between channels");
        }
        const auto gain = 10.0 * std::log10(outSquare / inSquare);
        expect(std::abs(gain - response.magnitudeDb(rate, response.centreHz)) < 0.03,
               "Glint filtered at a different frequency from its plot");

        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 4; ++frame)
        {
            if (frame == rate / 8)
            {
                settings[index(Param::autoWahRange)] = 100.0f;
                settings[index(Param::autoWahAttack)] = 2.0f;
                pedal.configure(settings, false);
            }
            const auto tone = 0.08f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 600.0 * frame / rate));
            const auto output = pedal.process({ tone, -tone });
            if (frame > rate / 16)
                expect(std::abs(output[0] - previous[0]) < 0.03f && output[0] == -output[1],
                       "Glint automation introduced a discontinuity or changed stereo balance");
            previous = output;
        }
    }
}

void envelopeFilterDsp()
{
    using namespace cyfrin;
    EnvelopeFilter filter;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto settings = defaults();
        settings[index(Param::envelopeFilterDepth)] = 0.0f;
        settings[index(Param::envelopeFilterCutoff)] = 1000.0f;
        settings[index(Param::envelopeFilterResonance)] = 2.0f;
        constexpr std::array probes { 90.0, 1000.0, 8000.0 };
        std::array<std::complex<double>, probes.size()> turns {};
        for (std::size_t i = 0; i < probes.size(); ++i)
            turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
        for (const auto mode : { ResonantMode::lowPass, ResonantMode::bandPass, ResonantMode::highPass })
        {
            filter.prepare(rate);
            settings[index(Param::envelopeFilterMode)] = static_cast<float>(index(mode));
            filter.configure(settings, true);
            const auto plot = ResonantResponse::design(rate, 1000.0f, 2.0f, mode);
            std::array<std::complex<double>, probes.size()> rotation {}, sums {};
            rotation.fill(1.0);
            for (unsigned frame = 0; frame < rate / 8; ++frame)
            {
                const auto output = filter.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
                expect(output[1] == 0.0f, "Kestrel leaked into the opposite channel");
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    sums[i] += rotation[i] * static_cast<double>(output[0]);
                    rotation[i] *= turns[i];
                }
            }
            for (std::size_t i = 0; i < probes.size(); ++i)
                expect(std::abs(20.0 * std::log10(std::abs(sums[i])) - plot.magnitudeDb(rate, probes[i])) < 0.04,
                       "Kestrel's plotted response differed from its measured impulse response");
            const auto passesBass = std::abs(sums.front()) > 0.98;
            const auto passesTreble = std::abs(sums.back()) > 0.98;
            expect(passesBass == (mode == ResonantMode::lowPass)
                   && passesTreble == (mode == ResonantMode::highPass),
                   "Kestrel passed the wrong frequency range");
            const auto peak = mode == ResonantMode::bandPass ? 1.0 : 2.0;
            expect(std::abs(std::abs(sums[1]) - peak) < 0.005, "Kestrel lost its expected gain at cutoff");
        }

        const auto hold = [rate, &filter](Stereo inputs, unsigned milliseconds)
        {
            for (unsigned frame = 0; frame < rate * milliseconds / 1000; ++frame)
                filter.process(inputs);
        };
        settings = defaults();
        settings[index(Param::envelopeFilterCutoff)] = 400.0f;
        for (const auto depth : { -100.0f, 100.0f })
        {
            filter.prepare(rate);
            settings[index(Param::envelopeFilterDepth)] = depth;
            filter.configure(settings, true);
            hold({}, 30);
            expect(std::abs(filter.cutoff() - 400.0f) < 0.01f, "Kestrel swept in silence");
            hold({ 0.0f, 0.35f }, 300);
            const auto endpoint = depth > 0 ? 3200.0f : 50.0f;
            expect(std::abs(filter.cutoff() / endpoint - 1.0f) < 0.0002f,
                   "Kestrel did not reach its signed sweep endpoint");
            hold({}, 1800);
            expect(std::abs(filter.cutoff() - 400.0f) < 0.35f, "Kestrel did not release to its base cutoff");
        }

        settings[index(Param::envelopeFilterCutoff)] = 4000.0f;
        filter.configure(settings, true);
        hold({ 0.35f, 0.0f }, 300);
        expect(std::abs(filter.cutoff() - 8000.0f) < 0.1f, "Kestrel exceeded its upper cutoff limit");
        settings[index(Param::envelopeFilterCutoff)] = 80.0f;
        settings[index(Param::envelopeFilterDepth)] = -100.0f;
        filter.configure(settings, true);
        hold({ 0.35f, 0.0f }, 300);
        expect(std::abs(filter.cutoff() - 31.25f) < 0.01f, "Kestrel exceeded its lower cutoff limit");

        filter.prepare(rate);
        settings[index(Param::envelopeFilterMode)] = 0.0f;
        settings[index(Param::envelopeFilterDepth)] = 0.0f;
        settings[index(Param::envelopeFilterCutoff)] = 480.0f;
        settings[index(Param::envelopeFilterResonance)] = 4.0f;
        filter.configure(settings, true);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 3; ++frame)
        {
            if (frame == rate / 12 || frame == rate / 6)
            {
                settings[index(Param::envelopeFilterMode)] = frame == rate / 12 ? 2.0f : 1.0f;
                settings[index(Param::envelopeFilterResonance)] = 1.4f;
                filter.configure(settings, false);
            }
            const auto tone = 0.08f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 440.0 * frame / rate));
            const auto output = filter.process({ tone, -tone });
            expect(std::abs(output[0]) < 0.4f && std::abs(output[0] - previous[0]) < 0.06f && output[0] == -output[1],
                   "Kestrel mode or resonance automation produced an unstable or discontinuous response");
            previous = output;
        }
    }
}

void resonantFilterDsp()
{
    using namespace cyfrin;
    ResonantFilter filter;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto settings = defaults();
        settings[index(Param::resonantFilterFrequency)] = 1000.0f;
        settings[index(Param::resonantFilterResonance)] = 3.0f;
        constexpr std::array probes { 80.0, 1000.0, 7000.0 };
        std::array<std::complex<double>, probes.size()> turns {};
        for (std::size_t i = 0; i < probes.size(); ++i)
            turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
        for (const auto mode : { ResonantMode::lowPass, ResonantMode::bandPass, ResonantMode::highPass, ResonantMode::notch })
        {
            settings[index(Param::resonantFilterMode)] = static_cast<float>(index(mode));
            for (const auto mix : { 0.0f, 50.0f, 100.0f })
            {
                filter.prepare(rate);
                settings[index(Param::resonantFilterMix)] = mix;
                filter.configure(settings, true);
                const auto plot = ResonantResponse::design(rate, 1000.0f, 3.0f, mode, mix);
                std::array<std::complex<double>, probes.size()> rotation {}, sums {};
                rotation.fill(1.0);
                for (unsigned frame = 0; frame < rate / 8; ++frame)
                {
                    const auto impulse = frame == 0 ? 1.0f : 0.0f;
                    const auto output = filter.process({ 0.0f, impulse });
                    expect(output[0] == 0.0f, "Aperture leaked across channels");
                    if (mix == 0.0f)
                        expect(output[1] == impulse, "Aperture's dry blend altered the input");
                    for (std::size_t i = 0; i < probes.size(); ++i)
                    {
                        sums[i] += rotation[i] * static_cast<double>(output[1]);
                        rotation[i] *= turns[i];
                    }
                }
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    const auto plotted = plot.magnitudeDb(rate, probes[i]);
                    const auto measured = std::abs(sums[i]);
                    if (plotted < -100.0)
                        expect(measured < 4.0e-6, "Aperture failed to reject the notch frequency");
                    else
                        expect(std::abs(20.0 * std::log10(measured) - plotted) < 0.035,
                               "Aperture's plotted dry/wet response differed from the measured impulse");
                }
                if (mode == ResonantMode::notch)
                    expect(std::abs(std::abs(sums[1]) - (1.0 - mix / 100.0)) < 4.0e-6,
                           "Aperture's notch depth did not follow its dry/wet mix");
            }
        }

        filter.prepare(rate);
        settings[index(Param::resonantFilterFrequency)] = 50.0f;
        settings[index(Param::resonantFilterResonance)] = 6.0f;
        settings[index(Param::resonantFilterMode)] = 0.0f;
        filter.configure(settings, true);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 2; ++frame)
        {
            if (frame == rate / 8 || frame == rate / 4)
            {
                const auto first = frame == rate / 8;
                settings[index(Param::resonantFilterFrequency)] = first ? 8000.0f : 50.0f;
                settings[index(Param::resonantFilterMode)] = first ? 3.0f : 2.0f;
                settings[index(Param::resonantFilterMix)] = first ? 30.0f : 100.0f;
                filter.configure(settings, false);
            }
            const auto tone = 0.045f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 680.0 * frame / rate));
            const auto output = filter.process({ tone, -tone });
            expect(std::abs(output[0]) < 0.35f && std::abs(output[0] - previous[0]) < 0.07f && output[0] == -output[1],
                   "Aperture automation produced an unstable or discontinuous response");
            previous = output;
        }
    }
}

void acousticSimulatorDsp()
{
    using namespace cyfrin;
    AcousticSimulator pedal;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto settings = defaults();
        constexpr std::array probes { 24.0, 91.0, 109.0, 166.0, 212.0, 690.0, 2350.0, 5100.0, 9700.0 };
        std::array<std::complex<double>, probes.size()> turns {};
        for (std::size_t i = 0; i < probes.size(); ++i)
            turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
        for (const auto voice : { AcousticVoice::concert, AcousticVoice::jumbo })
        {
            for (const auto mix : { 0.0f, 59.0f, 100.0f })
            {
                const auto air = voice == AcousticVoice::concert ? 15.0f : 85.0f;
                settings[index(Param::acousticSimulatorBody)] = 92.0f;
                settings[index(Param::acousticSimulatorAir)] = air;
                settings[index(Param::acousticSimulatorMix)] = mix;
                settings[index(Param::acousticSimulatorVoice)] = static_cast<float>(index(voice));
                pedal.prepare(rate);
                pedal.configure(settings, true);
                const auto response = AcousticSimulator::response(rate, { 92.0f, air, mix, voice });
                std::array<std::complex<double>, probes.size()> rotation {}, sums {};
                rotation.fill(1.0);
                for (unsigned frame = 0; frame < rate / 4; ++frame)
                {
                    const auto impulse = frame == 0 ? 1.0f : 0.0f;
                    const auto output = pedal.process({ impulse, 0.0f });
                    expect(output[1] == 0.0f, "Larkspur leaked audio into the opposite channel");
                    if (mix == 0.0f)
                        expect(output[0] == impulse, "Larkspur's dry signal was coloured");
                    for (std::size_t i = 0; i < probes.size(); ++i)
                    {
                        sums[i] += rotation[i] * static_cast<double>(output[0]);
                        rotation[i] *= turns[i];
                    }
                }
                for (std::size_t i = 0; i < probes.size(); ++i)
                    expect(std::abs(20.0 * std::log10(std::abs(sums[i])) - response.magnitudeDb(rate, probes[i])) < 0.03,
                           "Larkspur's model response did not match its impulse");
            }
        }

        const auto concert = AcousticSimulator::response(rate, { 100.0f, 0.0f, 100.0f, AcousticVoice::concert });
        const auto jumbo = AcousticSimulator::response(rate, { 100.0f, 0.0f, 100.0f, AcousticVoice::jumbo });
        const auto noBody = AcousticSimulator::response(rate, { 0.0f, 0.0f, 100.0f, AcousticVoice::jumbo });
        const auto bright = AcousticSimulator::response(rate, { 100.0f, 100.0f, 100.0f, AcousticVoice::jumbo });
        expect(jumbo.magnitudeDb(rate, 91.0) - concert.magnitudeDb(rate, 91.0) > 1.2,
               "Larkspur's voices did not have distinct low body resonances");
        expect(jumbo.magnitudeDb(rate, 91.0) - noBody.magnitudeDb(rate, 91.0) > 3.5,
               "Larkspur's Body control did not scale the resonances");
        expect(bright.magnitudeDb(rate, 5100.0) - jumbo.magnitudeDb(rate, 5100.0) > 10.9,
               "Larkspur's Air control did not reach its target gain");
        expect(std::abs(bright.magnitudeDb(rate, 91.0) - jumbo.magnitudeDb(rate, 91.0)) < 0.02,
               "Larkspur's Air control altered the low body resonance");

        pedal.prepare(rate);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 2; ++frame)
        {
            if (frame == rate / 8 || frame == rate / 4)
            {
                const auto first = frame == rate / 8;
                settings[index(Param::acousticSimulatorVoice)] = first ? 1.0f : 0.0f;
                settings[index(Param::acousticSimulatorBody)] = first ? 100.0f : 0.0f;
                settings[index(Param::acousticSimulatorAir)] = first ? 0.0f : 100.0f;
                settings[index(Param::acousticSimulatorMix)] = first ? 100.0f : 30.0f;
                pedal.configure(settings, false);
            }
            const auto tone = 0.06f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 180.0 * frame / rate));
            const auto output = pedal.process({ tone, -tone });
            expect(std::abs(output[0]) < 0.15f && std::abs(output[0] - previous[0]) < 0.02f && output[0] == -output[1],
                   "Larkspur automation produced a discontinuity or changed stereo balance");
            previous = output;
        }
    }
}

void transparentOverdriveDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::transparentGain)] = 18.0f;
        values[index(Param::transparentBlend)] = 100.0f;
        TransparentOverdrive pedal;
        pedal.prepare(rate);
        pedal.configure(values, true);
        expect(pedal.process({ 0.025f, -0.025f }) == Stereo { 0.025f, -0.025f } && pedal.process({}) == Stereo {},
               "Lucent coloured or delayed a transient below its clipping threshold");

        double harmonics = 0.0;
        std::complex<double> third {};
        for (unsigned i = 0; i < rate / 5; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * 400.0 * i / rate;
            const auto tone = static_cast<float>(0.32 * std::sin(phase));
            const auto wet = pedal.process({ tone, 0.0f });
            expect(wet[1] == 0.0f && std::isfinite(wet[0]), "Lucent leaked or produced non-finite audio");
            if (i >= rate / 10)
            {
                harmonics += std::abs(wet[0] - tone);
                third += static_cast<double>(wet[0]) * std::polar(1.0, -3.0 * phase);
            }
        }
        expect(harmonics / (rate / 10) > 0.09 && 2.0 * std::abs(third) / (rate / 10) > 0.014,
               "Lucent did not compress strong notes and produce measurable harmonics");

        values[index(Param::transparentBlend)] = 0.0f;
        pedal.configure(values, true);
        expect(pedal.process({ 0.7f, -0.8f }) == Stereo { 0.7f, -0.8f },
               "Lucent's zero Blend setting passed part of the clipping signal");
        values[index(Param::transparentTone)] = 6.0f;
        values[index(Param::transparentLevel)] = -6.0f;
        pedal.prepare(rate);
        pedal.configure(values, true);
        double bass = 0.0, treble = 0.0;
        for (unsigned i = 0; i < rate / 5; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * i / rate;
            const auto output = pedal.process({ 0.02f * static_cast<float>(std::sin(100.0 * phase)),
                                                0.02f * static_cast<float>(std::sin(6000.0 * phase)) });
            if (i >= rate / 10)
            {
                bass += static_cast<double>(output[0]) * output[0];
                treble += static_cast<double>(output[1]) * output[1];
            }
        }
        const auto inputEnergy = (rate / 10) * 0.02 * 0.02 / 2.0;
        expect(std::abs(std::sqrt(bass / inputEnergy) - dbToGain(-6.0f)) < 0.01
               && std::sqrt(treble / bass) > 1.45, "Lucent's Treble shelf or output Level was incorrect");
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::transparentOn)] = 1.0f;
    first[index(Param::transparentLevel)] = -6.0f;
    auto second = first;
    second[index(Param::transparentLevel)] = 6.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::transparentOverdrive) | slotBit(Slot::transparentOverdrive2) };
    Engine engine;
    engine.prepare(48000);
    std::array<float, 1024> input {};
    input[0] = 0.02f;
    engine.processRack(input.data(), nullptr, input.size(), chain.renderValues(first), chain.renderValues(second, 1),
                       chain.order, 120.0, false);
    expect(std::abs(input[Engine::latency] - 0.02f) < 1.0e-6f
           && std::count_if(input.begin(), input.end(), [](float sample) { return sample != 0.0f; }) == 1,
           "Lucent's two rack slots failed to apply independent levels at the existing rack latency");
}

void bluesOverdriveDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 48000u, 96000u, 192000u })
    {
        struct Response
        {
            std::array<std::complex<double>, 3> harmonics {};
            float onset = 0.0f, sustain = 0.0f;
        };
        auto values = defaults();
        values[index(Param::bluesLevel)] = 0.0f;
        const auto response = [&](double frequency, float amplitude)
        {
            BluesOverdrive pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            Response result;
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Briar leaked or produced non-finite audio");
                if (i < rate * 0.003)
                    result.onset = std::max(result.onset, std::abs(output[0]));
                if (i >= 2 * rate / 5)
                {
                    result.sustain = std::max(result.sustain, std::abs(output[0]));
                    for (std::size_t harmonic = 0; harmonic < result.harmonics.size(); ++harmonic)
                        result.harmonics[harmonic] += static_cast<double>(output[0]) * std::polar(1.0, -(harmonic + 1.0) * phase);
                }
            }
            return result;
        };

        const auto quiet = response(400.0, 0.015f);
        const auto loud = response(400.0, 0.25f);
        expect(std::abs(loud.harmonics[0] / quiet.harmonics[0]) < 10.0
               && std::abs(quiet.harmonics[1] / quiet.harmonics[0]) < 0.02
               && std::abs(loud.harmonics[1] / loud.harmonics[0]) > 0.06,
               "Briar failed to respond to strong notes with asymmetric saturation");
        expect(loud.onset > 1.45f * loud.sustain && quiet.onset < 1.2f * quiet.sustain,
               "Briar did not preserve the attack of stronger notes as compression built up");

        values[index(Param::bluesGain)] = 100.0f;
        const auto moreDrive = response(400.0, 0.25f);
        expect(std::abs(moreDrive.harmonics[2] / moreDrive.harmonics[0]) > 0.055,
               "Briar's Drive control failed to add higher harmonics");
        values[index(Param::bluesGain)] = 38.0f;
        values[index(Param::bluesBody)] = 0.0f;
        const auto thin = response(100.0, 0.006f);
        values[index(Param::bluesBody)] = 100.0f;
        const auto full = response(100.0, 0.006f);
        expect(std::abs(full.harmonics[0] / thin.harmonics[0]) > 3.5,
               "Briar's Body control did not drive more low end into clipping");
        values[index(Param::bluesTone)] = 0.0f;
        const auto dark = response(5000.0, 0.006f);
        values[index(Param::bluesTone)] = 100.0f;
        const auto bright = response(5000.0, 0.006f);
        expect(std::abs(bright.harmonics[0] / dark.harmonics[0]) > 2.5,
               "Briar's Tone control did not open the high end");
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::bluesOn)] = 1.0f;
    first[index(Param::bluesLevel)] = -12.0f;
    auto second = first;
    second[index(Param::bluesBody)] = 85.0f;
    second[index(Param::bluesGain)] = 68.0f;
    second[index(Param::bluesLevel)] = -6.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::bluesOverdrive) | slotBit(Slot::bluesOverdrive2) };
    Engine engine;
    engine.prepare(48000);
    BluesOverdrive primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.11f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(left[Engine::latency] > 0.0f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Briar's rack slots did not preserve their individual settings, stereo isolation or rack latency");
}

void midBoostOverdriveDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::midBoostDrive)] = 20.0f;
        values[index(Param::midBoostMids)] = 12.0f;
        values[index(Param::midBoostLevel)] = 0.0f;
        const auto measure = [&](double frequency, float amplitude)
        {
            MidBoostOverdrive pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < rate / 5; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Keystone leaked or produced non-finite audio");
                if (i >= rate / 10)
                {
                    fundamental += static_cast<double>(output[0]) * std::polar(1.0, -phase);
                    third += static_cast<double>(output[0]) * std::polar(1.0, -3.0 * phase);
                }
            }
            return std::array { 20.0 * std::log10(std::abs(fundamental) * 20.0 / (rate * amplitude)),
                                std::abs(third / fundamental) };
        };

        for (const auto centre : { 450.0f, 1600.0f })
        {
            values[index(Param::midBoostFocus)] = centre;
            const auto other = centre == 450.0f ? 1600.0f : 450.0f;
            expect(std::abs(measure(centre, 0.002f)[0] - 12.0) < 0.3
                   && measure(other, 0.002f)[0] < 2.4
                   && std::abs(measure(90, 0.002f)[0]) < 1.0
                   && std::abs(measure(7000, 0.002f)[0]) < 1.3,
                   "Keystone's Focus or Mids changed the full band instead of emphasizing the selected mids");
        }

        values[index(Param::midBoostFocus)] = 800.0f;
        values[index(Param::midBoostDrive)] = 0.0f;
        const auto lowDrive = measure(800, 0.25f);
        values[index(Param::midBoostDrive)] = 100.0f;
        const auto highDrive = measure(800, 0.25f);
        expect(highDrive[0] < lowDrive[0] - 7.0 && highDrive[1] > 4.0 * lowDrive[1]
               && measure(90, 0.25f)[1] < 0.018,
               "Keystone's Drive did not compress and saturate the selected band independently");

        MidBoostOverdrive pedal;
        pedal.prepare(rate);
        values[index(Param::midBoostMids)] = 0.0f;
        pedal.configure(values, true);
        expect(pedal.process({ 0.5f, -0.3f }) == Stereo { 0.5f, -0.3f } && pedal.process({}) == Stereo {},
               "Keystone's zero Mids setting altered the dry path");
        auto previous = 0.0f;
        for (unsigned i = 0; i < rate / 6; ++i)
        {
            if (i % 701 == 0)
            {
                const auto high = (i / 701) % 2 == 0;
                values[index(Param::midBoostFocus)] = high ? 1600.0f : 450.0f;
                values[index(Param::midBoostMids)] = high ? 16.0f : 0.0f;
                values[index(Param::midBoostDrive)] = high ? 100.0f : 0.0f;
                pedal.configure(values, false);
            }
            const auto tone = 0.03f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 550.0 * i / rate));
            const auto output = pedal.process({ tone, 0.0f })[0];
            expect(std::isfinite(output) && std::abs(output - previous) < 0.06f,
                   "Keystone jumped or went unstable during live automation");
            previous = output;
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::midBoostOn)] = 1.0f;
    first[index(Param::midBoostFocus)] = 470.0f;
    first[index(Param::midBoostLevel)] = -7.0f;
    auto second = first;
    second[index(Param::midBoostFocus)] = 1280.0f;
    second[index(Param::midBoostMids)] = 13.0f;
    second[index(Param::midBoostLevel)] = -2.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::midBoostOverdrive) | slotBit(Slot::midBoostOverdrive2) };
    Engine engine;
    engine.prepare(48000);
    MidBoostOverdrive primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.08f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(left[Engine::latency] > 0.0f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Keystone's rack instances lost their independent settings, stereo isolation or timing");
}

void britishDistortionDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, second, third; };
        auto values = defaults();
        values[index(Param::britishLevel)] = 0.0f;
        const auto measure = [&](double frequency, float amplitude)
        {
            BritishDistortion pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            for (unsigned i = 0; i < rate / 4; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Redcrest leaked or produced non-finite audio");
                if (i >= 3 * rate / 20)
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(output[0]) * std::polar(1.0, -(j + 1.0) * phase);
            }
            return Response { 20.0 * std::log10(std::abs(harmonics[0]) * 20.0 / (rate * amplitude)),
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]) };
        };

        values[index(Param::britishDrive)] = 20.0f;
        values[index(Param::britishTight)] = 0.0f;
        const auto looseBass = measure(80.0, 0.004f);
        const auto looseMid = measure(900.0, 0.004f);
        values[index(Param::britishTight)] = 100.0f;
        expect(looseBass.gainDb - measure(80.0, 0.004f).gainDb > 12.0
               && std::abs(looseMid.gainDb - measure(900.0, 0.004f).gainDb) < 1.3,
               "Redcrest's Tight control did not selectively reduce the low end");
        values[index(Param::britishTone)] = 0.0f;
        const auto dark = measure(5000.0, 0.004f);
        values[index(Param::britishTone)] = 100.0f;
        expect(measure(5000.0, 0.004f).gainDb - dark.gainDb > 10.0,
               "Redcrest's Tone control did not change the treble after clipping");

        values = defaults();
        values[index(Param::britishLevel)] = 0.0f;
        values[index(Param::britishDrive)] = 0.0f;
        const auto lowDrive = measure(550.0, 0.13f);
        values[index(Param::britishDrive)] = 55.0f;
        const auto crunch = measure(550.0, 0.13f);
        expect(crunch.gainDb > lowDrive.gainDb + 7.0 && crunch.second > 0.035 && crunch.third > 0.24
               && lowDrive.third < 0.01, "Redcrest did not respond to Drive with the expected cascaded clipping");

        BritishDistortion pedal;
        pedal.prepare(rate);
        float previous = 0.0f;
        for (unsigned i = 0; i < rate / 8; ++i)
        {
            if (i % 797 == 0)
            {
                const auto position = (i / 797) % 2 == 0 ? 100.0f : 0.0f;
                values[index(Param::britishDrive)] = position;
                values[index(Param::britishTight)] = position;
                values[index(Param::britishTone)] = position;
                pedal.configure(values, false);
            }
            const auto tone = 0.13f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 230.0 * i / rate));
            const auto output = pedal.process({ tone, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.35f,
                   "Redcrest leaked audio or jumped during live parameter changes");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::britishOn)] = 1.0f;
    first[index(Param::britishLevel)] = -9.0f;
    auto second = first;
    second[index(Param::britishLevel)] = -12.0f;
    second[index(Param::britishTight)] = 86.0f;
    second[index(Param::britishDrive)] = 35.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::britishDistortion) | slotBit(Slot::britishDistortion2) };
    Engine engine;
    engine.prepare(48000);
    BritishDistortion primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.11f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Redcrest's rack instances lost their independent settings, stereo isolation or timing");
}

void hardClipDistortionDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, second, third, mean; };
        auto values = defaults();
        values[index(Param::hardClipLevel)] = 0.0f;
        values[index(Param::hardClipFilter)] = 30.0f;
        const auto measure = [&](double frequency, float amplitude)
        {
            HardClipDistortion pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            double sum = 0.0;
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Rivet leaked or produced non-finite audio");
                if (i >= 2 * rate / 5)
                {
                    sum += output[0];
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(output[0]) * std::polar(1.0, -(j + 1.0) * phase);
                }
            }
            return Response { 20.0 * std::log10(std::abs(harmonics[0]) * 20.0 / (rate * amplitude)),
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]),
                              sum * 10.0 / rate };
        };

        values[index(Param::hardClipDrive)] = 0.0f;
        const auto clean = measure(450.0, 0.16f);
        values[index(Param::hardClipDrive)] = 75.0f;
        const auto clipped = measure(450.0, 0.16f);
        expect(clean.third < 1.0e-5 && clipped.gainDb > clean.gainDb + 8.0
               && clipped.third > 0.30 && clipped.second < 1.0e-5,
               "Rivet did not preserve the linear region or produce symmetric hard clipping");
        values[index(Param::hardClipAsymmetry)] = 100.0f;
        const auto asymmetric = measure(450.0, 0.16f);
        expect(asymmetric.second > 0.025 && std::abs(asymmetric.mean) < 2.0e-6,
               "Rivet's Asymmetry did not add even harmonics or failed to block DC");

        values[index(Param::hardClipDrive)] = 30.0f;
        values[index(Param::hardClipAsymmetry)] = 0.0f;
        values[index(Param::hardClipFilter)] = 0.0f;
        const auto open = measure(4000.0, 0.003f);
        values[index(Param::hardClipFilter)] = 100.0f;
        expect(open.gainDb - measure(4000.0, 0.003f).gainDb > 39.0,
               "Rivet's Filter did not close the high end");

        HardClipDistortion pedal;
        pedal.prepare(rate);
        float previous = 0.0f;
        for (unsigned i = 0; i < rate / 8; ++i)
        {
            if (i % 839 == 0)
            {
                const auto position = (i / 839) % 2 == 0 ? 0.0f : 100.0f;
                values[index(Param::hardClipDrive)] = 85.0f;
                values[index(Param::hardClipAsymmetry)] = position;
                values[index(Param::hardClipFilter)] = position;
                values[index(Param::hardClipLevel)] = -12.0f;
                pedal.configure(values, false);
            }
            const auto input = 0.16f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 230.0 * i / rate));
            const auto output = pedal.process({ input, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.2f,
                   "Rivet jumped or leaked audio during a Filter and Asymmetry sweep");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::hardClipOn)] = 1.0f;
    first[index(Param::hardClipLevel)] = -9.0f;
    auto second = first;
    second[index(Param::hardClipLevel)] = -5.0f;
    second[index(Param::hardClipAsymmetry)] = 71.0f;
    second[index(Param::hardClipFilter)] = 18.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::hardClipDistortion) | slotBit(Slot::hardClipDistortion2) };
    Engine engine;
    engine.prepare(48000);
    HardClipDistortion primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.19f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Rivet's rack instances lost their independent settings, stereo separation or timing");
}

void modernDistortionDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::modernLevel)] = 0.0f;
        values[index(Param::modernContour)] = 0.0f;
        values[index(Param::modernPresence)] = 0.0f;
        const auto spectrum = [&]<std::size_t Size>(const std::array<double, Size>& frequencies, auto input)
        {
            ModernDistortion pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, Size> sums {};
            for (unsigned i = 0; i < rate / 4; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * i / rate;
                const auto output = pedal.process({ static_cast<float>(input(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Gravemark leaked or produced non-finite audio");
                if (i >= 3 * rate / 20)
                    for (std::size_t j = 0; j < sums.size(); ++j)
                        sums[j] += static_cast<double>(output[0]) * std::polar(1.0, -phase * frequencies[j]);
            }
            return sums;
        };
        const auto response = [&](double frequency, double amplitude)
        {
            return spectrum(std::array { frequency, 2.0 * frequency, 3.0 * frequency },
                            [=](double phase) { return amplitude * std::sin(frequency * phase); });
        };
        const auto gain = [&](double frequency, double amplitude)
        {
            return 20.0 * std::log10(std::abs(response(frequency, amplitude)[0]) * 20.0 / (rate * amplitude));
        };

        values[index(Param::modernDrive)] = 35.0f;
        values[index(Param::modernTight)] = 0.0f;
        const auto looseBass = gain(80.0, 0.006);
        const auto looseTreble = gain(1600.0, 0.006);
        values[index(Param::modernTight)] = 100.0f;
        expect(looseBass - gain(80.0, 0.006) > 19.0
               && std::abs(looseTreble - gain(1600.0, 0.006)) < 0.3,
               "Gravemark's Tight control changed the treble instead of the bass voicing");
        values[index(Param::modernDrive)] = 62.0f;
        const auto sidebands = [&]
        {
            const auto sums = spectrum(std::array { 1200.0, 1040.0, 1120.0, 1280.0, 1360.0 },
                [](double phase) { return 0.16 * std::sin(80.0 * phase) + 0.07 * std::sin(1200.0 * phase); });
            double energy = 0.0;
            for (std::size_t i = 1; i < sums.size(); ++i)
                energy += std::norm(sums[i]);
            return 10.0 * std::log10(energy / std::norm(sums[0]));
        };
        const auto tightIntermodulation = sidebands();
        values[index(Param::modernTight)] = 0.0f;
        expect(tightIntermodulation < sidebands() - 30.0,
               "Gravemark's crossover did not reduce bass intermodulation at high Tight");

        values[index(Param::modernTight)] = 58.0f;
        values[index(Param::modernContour)] = -10.0f;
        const auto scooped = gain(820.0, 0.07);
        values[index(Param::modernContour)] = 6.0f;
        expect(std::abs(gain(820.0, 0.07) - scooped - 16.0) < 0.08,
               "Gravemark's Contour did not reach both midrange gain targets");
        values[index(Param::modernContour)] = 0.0f;
        values[index(Param::modernPresence)] = -6.0f;
        const auto dark = gain(4500.0, 0.01);
        const auto darkMid = gain(500.0, 0.01);
        values[index(Param::modernPresence)] = 6.0f;
        expect(gain(4500.0, 0.01) - dark > 5.0 && std::abs(gain(500.0, 0.01) - darkMid) < 0.6,
               "Gravemark's Presence did not adjust the top end independently");
        values[index(Param::modernPresence)] = 0.0f;
        values[index(Param::modernDrive)] = 0.0f;
        const auto lowDrive = response(600.0, 0.12);
        values[index(Param::modernDrive)] = 100.0f;
        const auto highDrive = response(600.0, 0.12);
        expect(std::abs(lowDrive[2] / lowDrive[0]) < 0.14 && std::abs(highDrive[2] / highDrive[0]) > 0.37,
               "Gravemark's Drive did not intensify the upper-band clipping");

        ModernDistortion pedal;
        pedal.prepare(rate);
        auto previous = 0.0f;
        for (unsigned i = 0; i < rate / 10; ++i)
        {
            if (i % 743 == 0)
            {
                const auto high = (i / 743) % 2 == 0;
                values[index(Param::modernTight)] = high ? 100.0f : 0.0f;
                values[index(Param::modernContour)] = high ? 6.0f : -10.0f;
                values[index(Param::modernPresence)] = high ? 6.0f : -6.0f;
                values[index(Param::modernLevel)] = -14.0f;
                pedal.configure(values, false);
            }
            const auto sample = 0.1f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 190.0 * i / rate));
            const auto output = pedal.process({ sample, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.22f,
                   "Gravemark leaked or jumped during a Tight, Contour and Presence sweep");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::modernOn)] = 1.0f;
    first[index(Param::modernLevel)] = -6.0f;
    auto second = first;
    second[index(Param::modernTight)] = 95.0f;
    second[index(Param::modernContour)] = 4.0f;
    second[index(Param::modernLevel)] = -10.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::modernDistortion) | slotBit(Slot::modernDistortion2) };
    Engine engine;
    engine.prepare(48000);
    ModernDistortion primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.18f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Gravemark's rack instances lost their independent settings, stereo separation or timing");
}

void metalDistortionDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, third; };
        auto values = defaults();
        values[index(Param::metalLevel)] = 0.0f;
        values[index(Param::metalScoop)] = 0.0f;
        values[index(Param::metalDrive)] = 20.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            MetalDistortion pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < rate / 4; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Slagline leaked or produced non-finite audio");
                if (i >= 3 * rate / 20)
                {
                    fundamental += static_cast<double>(output[0]) * std::polar(1.0, -phase);
                    third += static_cast<double>(output[0]) * std::polar(1.0, -3.0 * phase);
                }
            }
            return Response { 20.0 * std::log10(std::abs(fundamental) * 20.0 / (rate * amplitude)),
                              std::abs(third / fundamental) };
        };
        values[index(Param::metalTight)] = 0.0f;
        const auto looseBass = measure(80.0, 0.0025);
        const auto looseMid = measure(1500.0, 0.0025);
        values[index(Param::metalTight)] = 100.0f;
        expect(looseBass.gainDb - measure(80.0, 0.0025).gainDb > 25.0
               && std::abs(looseMid.gainDb - measure(1500.0, 0.0025).gainDb) < 0.1,
               "Slagline's Tight control did not selectively cut bass before clipping");

        values[index(Param::metalTight)] = 52.0f;
        const auto atLow = measure(300.0, 0.06).gainDb;
        const auto atHigh = measure(1800.0, 0.06).gainDb;
        values[index(Param::metalScoop)] = 18.0f;
        for (const auto centre : { 300.0f, 1800.0f })
        {
            const auto low = centre == 300.0f;
            values[index(Param::metalScoopFrequency)] = centre;
            expect(std::abs(measure(centre, 0.06).gainDb - (low ? atLow : atHigh) + 18.0) < 0.08
                   && std::abs(measure(low ? 1800.0 : 300.0, 0.06).gainDb - (low ? atHigh : atLow)) < 0.7,
                   "Slagline's Mid Frequency and Scoop did not move a selective 18 dB mid cut");
        }
        values[index(Param::metalScoop)] = 0.0f;
        values[index(Param::metalEdge)] = 0.0f;
        const auto dark = measure(5500.0, 0.003);
        const auto darkMid = measure(500.0, 0.003);
        values[index(Param::metalEdge)] = 100.0f;
        expect(measure(5500.0, 0.003).gainDb - dark.gainDb > 8.5
               && std::abs(measure(500.0, 0.003).gainDb - darkMid.gainDb) < 0.5,
               "Slagline's Edge did not open the treble independently");

        values[index(Param::metalDrive)] = 0.0f;
        const auto lowDrive = measure(550.0, 0.08);
        values[index(Param::metalDrive)] = 100.0f;
        const auto highDrive = measure(550.0, 0.08);
        expect(lowDrive.third < 0.03 && highDrive.third > 0.30,
               "Slagline's Drive did not add strong clipping harmonics");

        MetalDistortion pedal;
        pedal.prepare(rate);
        float previous = 0.0f;
        for (unsigned i = 0; i < rate / 10; ++i)
        {
            if (i % 727 == 0)
            {
                const auto high = (i / 727) % 2 == 0;
                values[index(Param::metalTight)] = high ? 100.0f : 0.0f;
                values[index(Param::metalScoopFrequency)] = high ? 1800.0f : 300.0f;
                values[index(Param::metalScoop)] = high ? 18.0f : 0.0f;
                values[index(Param::metalEdge)] = high ? 100.0f : 0.0f;
                values[index(Param::metalLevel)] = -12.0f;
                pedal.configure(values, false);
            }
            const auto input = 0.13f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 230.0 * i / rate));
            const auto output = pedal.process({ input, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.22f,
                   "Slagline leaked or jumped during live filter and scoop sweeps");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::metalOn)] = 1.0f;
    first[index(Param::metalLevel)] = -8.0f;
    auto second = first;
    second[index(Param::metalLevel)] = -5.0f;
    second[index(Param::metalScoopFrequency)] = 1310.0f;
    second[index(Param::metalScoop)] = 4.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::metalDistortion) | slotBit(Slot::metalDistortion2) };
    Engine engine;
    engine.prepare(48000);
    MetalDistortion primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.16f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Slagline's rack instances lost their independent settings, stereo separation or timing");
}

void siliconFuzzDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::siliconFuzzLevel)] = 0.0f;
        const auto decay = [&](float bias)
        {
            SiliconFuzz pedal;
            pedal.prepare(rate);
            auto settings = values;
            settings[index(Param::siliconFuzzBias)] = bias;
            pedal.configure(settings, true);
            std::array<double, 2> energy {};
            for (unsigned i = 0; i < rate; ++i)
            {
                const auto time = static_cast<double>(i) / rate;
                const auto amplitude = 0.19 * std::exp(-time / 0.16);
                const auto input = amplitude * std::sin(2.0 * std::numbers::pi * 400.0 * time);
                const auto output = pedal.process({ static_cast<float>(input), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Quill leaked or produced non-finite audio");
                const auto square = static_cast<double>(output[0]) * output[0];
                if (time >= 0.05 && time < 0.13)
                    energy[0] += square;
                if (time >= 0.70 && time < 0.78)
                    energy[1] += square;
            }
            return std::array { std::sqrt(energy[0] / (0.08 * rate)), std::sqrt(energy[1] / (0.08 * rate)) };
        };
        const auto starved = decay(0.0f);
        const auto sustained = decay(100.0f);
        expect(starved[0] > 0.24 && sustained[0] > 0.35 && starved[1] < 1.0e-6 && sustained[1] > 0.045,
               "Quill's Bias did not turn the note decay from sustained fuzz into gated breakup");

        const auto measure = [&](double frequency, float amplitude)
        {
            SiliconFuzz pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < rate / 3; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f })[0];
                if (i >= rate / 5 && i < 3 * rate / 10)
                {
                    fundamental += static_cast<double>(output) * std::polar(1.0, -phase);
                    third += static_cast<double>(output) * std::polar(1.0, -3.0 * phase);
                }
            }
            return std::array { std::abs(fundamental), std::abs(third / fundamental) };
        };
        values[index(Param::siliconFuzzBias)] = 100.0f;
        values[index(Param::siliconFuzzDrive)] = 0.0f;
        const auto mild = measure(440.0, 0.032f);
        values[index(Param::siliconFuzzDrive)] = 100.0f;
        const auto heavy = measure(440.0, 0.032f);
        expect(mild[1] < 0.03 && heavy[1] > 0.28 && heavy[0] > 3.8 * mild[0],
               "Quill's Fuzz control did not increase the drive and harmonics");
        values[index(Param::siliconFuzzDrive)] = 30.0f;
        values[index(Param::siliconFuzzTone)] = 0.0f;
        const auto mellow = measure(5500.0, 0.002f);
        values[index(Param::siliconFuzzTone)] = 100.0f;
        expect(measure(5500.0, 0.002f)[0] > 2.7 * mellow[0],
               "Quill's Tone did not open the high end");

        const auto recovery = [&](bool priorNote)
        {
            SiliconFuzz pedal;
            pedal.prepare(rate);
            auto settings = defaults();
            settings[index(Param::siliconFuzzBias)] = 40.0f;
            settings[index(Param::siliconFuzzLevel)] = 0.0f;
            pedal.configure(settings, true);
            std::complex<double> weak {};
            for (unsigned i = 0; i < rate / 5; ++i)
            {
                const auto time = static_cast<double>(i) / rate;
                const auto amplitude = time < 0.08 ? (priorNote ? 0.16 : 0.0) : 0.012;
                const auto phase = 2.0 * std::numbers::pi * (time < 0.08 ? 400.0 : 600.0) * time;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f })[0];
                if (time >= 0.09 && time < 0.11)
                    weak += static_cast<double>(output) * std::polar(1.0, -phase);
            }
            return std::abs(weak);
        };
        expect(recovery(true) < 0.22 * recovery(false),
               "Quill's bias circuit did not retain the preceding attack during the weak probe");

        SiliconFuzz pedal;
        pedal.prepare(rate);
        for (unsigned i = 0; i < rate / 15; ++i)
        {
            if (i % 503 == 0)
            {
                values[index(Param::siliconFuzzBias)] = (i / 503) % 2 == 0 ? 0.0f : 100.0f;
                pedal.configure(values, false);
            }
            expect(pedal.process({}) == Stereo {}, "Quill produced a click from a Bias sweep during silence");
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::siliconFuzzOn)] = 1.0f;
    first[index(Param::siliconFuzzLevel)] = -8.0f;
    auto second = first;
    second[index(Param::siliconFuzzLevel)] = -5.0f;
    second[index(Param::siliconFuzzBias)] = 92.0f;
    second[index(Param::siliconFuzzTone)] = 24.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::siliconFuzz) | slotBit(Slot::siliconFuzz2) };
    Engine engine;
    engine.prepare(48000);
    SiliconFuzz primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.13f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Quill's rack instances lost their independent settings, stereo separation or timing");
}

void germaniumFuzzDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double fundamental, second, third; };
        auto values = defaults();
        values[index(Param::germaniumFuzzLevel)] = 0.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            GermaniumFuzz pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            for (unsigned i = 0; i < rate; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto result = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(result[1] == 0.0f && std::isfinite(result[0]), "Patina leaked or produced non-finite audio");
                if (i >= 9 * rate / 10)
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(result[0]) * std::polar(1.0, -(j + 1.0) * phase);
            }
            return Response { std::abs(harmonics[0]) * 20.0 / rate,
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]) };
        };
        const auto quiet = measure(440.0, 0.003);
        const auto loud = measure(440.0, 0.11);
        expect(quiet.fundamental > 0.023 && std::hypot(quiet.second, quiet.third) < 0.015
               && std::hypot(loud.second, loud.third) > 0.17,
               "Patina did not clean up without gating the lower input");
        values[index(Param::germaniumFuzzTemperature)] = 10.0f;
        const auto cold = measure(440.0, 0.11);
        values[index(Param::germaniumFuzzTemperature)] = 45.0f;
        const auto warm = measure(440.0, 0.11);
        expect(warm.second > 2.0 * cold.second && warm.third < 0.8 * cold.third,
               "Patina's temperature control did not shift the harmonic balance");

        values[index(Param::germaniumFuzzTemperature)] = 24.0f;
        values[index(Param::germaniumFuzzDrive)] = 0.0f;
        const auto clean = measure(440.0, 0.022);
        values[index(Param::germaniumFuzzDrive)] = 100.0f;
        const auto fuzzy = measure(440.0, 0.022);
        expect(clean.third < 0.01 && fuzzy.third > 0.14 && fuzzy.fundamental > 5.0 * clean.fundamental,
               "Patina's Fuzz did not drive the smooth clipping stage");
        values[index(Param::germaniumFuzzDrive)] = 58.0f;
        values[index(Param::germaniumFuzzTone)] = 0.0f;
        const auto dark = measure(5500.0, 0.001);
        values[index(Param::germaniumFuzzTone)] = 100.0f;
        expect(measure(5500.0, 0.001).fundamental > 2.8 * dark.fundamental,
               "Patina's Tone did not brighten the output");

        GermaniumFuzz pedal;
        pedal.prepare(rate);
        for (unsigned i = 0; i < rate / 15; ++i)
        {
            if (i % 503 == 0)
            {
                values[index(Param::germaniumFuzzTemperature)] = (i / 503) % 2 == 0 ? 10.0f : 45.0f;
                pedal.configure(values, false);
            }
            expect(pedal.process({}) == Stereo {}, "Patina produced a click from a temperature sweep during silence");
        }
    }

    const auto recovery = [](bool priorNote)
    {
        constexpr unsigned rate = 48000;
        GermaniumFuzz pedal;
        pedal.prepare(rate);
        auto values = defaults();
        values[index(Param::germaniumFuzzLevel)] = 0.0f;
        pedal.configure(values, true);
        std::array<std::complex<double>, 2> sum {};
        for (unsigned i = 0; i < 4 * rate; ++i)
        {
            const auto time = static_cast<double>(i) / rate;
            const auto amplitude = time < 1.0 ? (priorNote ? 0.19 : 0.0) : 0.002;
            const auto phase = 2.0 * std::numbers::pi * 400.0 * time;
            const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f })[0];
            if (time >= 1.08 && time < 1.18)
                sum[0] += static_cast<double>(output) * std::polar(1.0, -phase);
            if (time >= 3.80 && time < 3.90)
                sum[1] += static_cast<double>(output) * std::polar(1.0, -phase);
        }
        return std::array { std::abs(sum[0]), std::abs(sum[1]) };
    };
    const auto rested = recovery(false);
    const auto heated = recovery(true);
    expect(heated[0] < 0.93 * rested[0] && std::abs(heated[1] / rested[1] - 1.0) < 0.003,
           "Patina's bias did not shift under sustained playing and recover afterwards");

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::germaniumFuzzOn)] = 1.0f;
    first[index(Param::germaniumFuzzLevel)] = -8.0f;
    auto second = first;
    second[index(Param::germaniumFuzzLevel)] = -5.0f;
    second[index(Param::germaniumFuzzTemperature)] = 42.0f;
    second[index(Param::germaniumFuzzTone)] = 24.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::germaniumFuzz) | slotBit(Slot::germaniumFuzz2) };
    Engine engine;
    engine.prepare(48000);
    GermaniumFuzz primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.13f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Patina's rack instances lost their independent settings, stereo separation or timing");
}

void octaveFuzzDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::octaveFuzzLevel)] = 0.0f;
        const auto measure = [&]<std::size_t Size>(const std::array<double, Size>& frequencies, auto input)
        {
            OctaveFuzz pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, Size> sums {};
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * i / rate;
                const auto output = pedal.process({ static_cast<float>(input(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Halation leaked or produced non-finite audio");
                if (i >= 2 * rate / 5)
                    for (std::size_t j = 0; j < sums.size(); ++j)
                        sums[j] += static_cast<double>(output[0]) * std::polar(1.0, -phase * frequencies[j]);
            }
            std::array<double, Size> amplitudes {};
            for (std::size_t j = 0; j < amplitudes.size(); ++j)
                amplitudes[j] = std::abs(sums[j]) * 20.0 / rate;
            return amplitudes;
        };
        const auto singleNote = [&]
        {
            return measure(std::array { 440.0, 880.0, 1320.0 }, [](double phase) { return 0.12 * std::sin(440.0 * phase); });
        };
        values[index(Param::octaveFuzzMix)] = 0.0f;
        const auto base = singleNote();
        values[index(Param::octaveFuzzMix)] = 50.0f;
        const auto mixed = singleNote();
        values[index(Param::octaveFuzzMix)] = 100.0f;
        const auto octave = singleNote();
        expect(base[0] > 0.65 && base[1] < 1.0e-5 && base[2] > 0.12
               && octave[0] < 1.0e-5 && octave[1] > 0.53 && octave[2] < 1.0e-5,
               "Halation's octave blend did not switch between symmetric fuzz and full-wave doubling");
        expect(std::abs(2.0 * mixed[0] - base[0]) < 1.0e-5 && std::abs(2.0 * mixed[1] - octave[1]) < 1.0e-5,
               "Halation's midpoint was not an equal blend of the two paths");

        const auto intermodulation = [&]
        {
            return measure(std::array { 160.0, 780.0 }, [](double phase)
            {
                return 0.075 * std::sin(310.0 * phase) + 0.075 * std::sin(470.0 * phase);
            });
        };
        const auto octaveIntermodulation = intermodulation();
        values[index(Param::octaveFuzzMix)] = 0.0f;
        const auto baseIntermodulation = intermodulation();
        expect(octaveIntermodulation[0] > 0.35 && octaveIntermodulation[1] > 0.35
               && baseIntermodulation[0] < 1.0e-5 && baseIntermodulation[1] < 1.0e-5,
               "Halation's octave path did not produce the two-note rectifier products");
        const auto highNote = [&]
        {
            return measure(std::array { 5400.0 }, [](double phase) { return 0.005 * std::sin(5400.0 * phase); })[0];
        };
        values[index(Param::octaveFuzzTone)] = 0.0f;
        const auto dark = highNote();
        values[index(Param::octaveFuzzTone)] = 100.0f;
        expect(highNote() > 2.8 * dark, "Halation's Tone did not brighten the output");
        const auto fuzzHarmonic = [&]
        {
            const auto amplitudes = measure(std::array { 440.0, 1320.0 },
                [](double phase) { return 0.08 * std::sin(440.0 * phase); });
            return amplitudes[1] / amplitudes[0];
        };
        values[index(Param::octaveFuzzDrive)] = 0.0f;
        const auto mild = fuzzHarmonic();
        values[index(Param::octaveFuzzDrive)] = 100.0f;
        expect(mild < 0.01 && fuzzHarmonic() > 0.28, "Halation's Fuzz control did not increase the clipping");

        OctaveFuzz pedal;
        pedal.prepare(rate);
        float previous = 0.0f;
        for (unsigned i = 0; i < rate / 10; ++i)
        {
            if (i % 733 == 0)
            {
                const auto high = (i / 733) % 2 == 0;
                values[index(Param::octaveFuzzMix)] = high ? 100.0f : 0.0f;
                values[index(Param::octaveFuzzTone)] = high ? 100.0f : 0.0f;
                values[index(Param::octaveFuzzLevel)] = -12.0f;
                pedal.configure(values, false);
            }
            const auto tone = 0.13f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 250.0 * i / rate));
            const auto output = pedal.process({ tone, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.19f,
                   "Halation leaked or jumped during a live octave sweep");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::octaveFuzzOn)] = 1.0f;
    first[index(Param::octaveFuzzLevel)] = -8.0f;
    auto second = first;
    second[index(Param::octaveFuzzLevel)] = -5.0f;
    second[index(Param::octaveFuzzMix)] = 83.0f;
    second[index(Param::octaveFuzzTone)] = 24.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::octaveFuzz) | slotBit(Slot::octaveFuzz2) };
    Engine engine;
    engine.prepare(48000);
    OctaveFuzz primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.13f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Halation's rack instances lost their independent settings, stereo separation or timing");
}

void tubeSaturationDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, second, third; };
        auto values = defaults();
        values[index(Param::tubeSaturationLevel)] = 0.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            TubeSaturation pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Filament leaked or produced non-finite audio");
                if (i >= 2 * rate / 5)
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(output[0]) * std::polar(1.0, -(j + 1.0) * phase);
            }
            return Response { 20.0 * std::log10(std::abs(harmonics[0]) * 20.0 / (rate * amplitude)),
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]) };
        };
        const auto quiet = measure(440.0, 0.012);
        const auto loud = measure(440.0, 0.26);
        expect(quiet.second < 0.005 && loud.second > 0.055 && loud.third < 0.025
               && quiet.gainDb - loud.gainDb > 1.4,
               "Filament did not move from gentle gain into even-harmonic saturation");
        values[index(Param::tubeSaturationDrive)] = 60.0f;
        values[index(Param::tubeSaturationSag)] = 0.0f;
        values[index(Param::tubeSaturationBias)] = 0.0f;
        const auto cold = measure(440.0, 0.12);
        values[index(Param::tubeSaturationBias)] = 100.0f;
        const auto hot = measure(440.0, 0.12);
        expect(cold.second > 0.17 && hot.second < 0.065 && cold.third > 0.06,
               "Filament's Bias did not change asymmetry and cutoff");
        values[index(Param::tubeSaturationBias)] = 52.0f;
        values[index(Param::tubeSaturationDrive)] = 0.0f;
        const auto lowDrive = measure(440.0, 0.12);
        values[index(Param::tubeSaturationDrive)] = 100.0f;
        const auto highDrive = measure(440.0, 0.12);
        expect(highDrive.gainDb - lowDrive.gainDb > 17.0 && highDrive.third > 0.11,
               "Filament's Drive did not push the loaded triode into saturation");
        values[index(Param::tubeSaturationDrive)] = 40.0f;
        values[index(Param::tubeSaturationTone)] = 0.0f;
        const auto dark = measure(5500.0, 0.002);
        values[index(Param::tubeSaturationTone)] = 100.0f;
        expect(measure(5500.0, 0.002).gainDb - dark.gainDb > 7.0, "Filament's Tone did not brighten its output");

        TubeSaturation pedal;
        pedal.prepare(rate);
        for (unsigned i = 0; i < rate / 12; ++i)
        {
            if (i % 647 == 0)
            {
                const auto position = (i / 647) % 2 == 0 ? 0.0f : 100.0f;
                values[index(Param::tubeSaturationBias)] = position;
                values[index(Param::tubeSaturationSag)] = position;
                pedal.configure(values, false);
            }
            expect(pedal.process({}) == Stereo {}, "Filament's Bias or Sag sweep produced a click during silence");
        }
    }

    const auto supply = [](float sag, bool burst)
    {
        constexpr unsigned rate = 48000;
        TubeSaturation pedal;
        pedal.prepare(rate);
        auto values = defaults();
        values[index(Param::tubeSaturationDrive)] = 75.0f;
        values[index(Param::tubeSaturationSag)] = sag;
        values[index(Param::tubeSaturationLevel)] = 0.0f;
        pedal.configure(values, true);
        std::array<std::complex<double>, 3> peaks {};
        for (unsigned i = 0; i < rate; ++i)
        {
            const auto time = static_cast<double>(i) / rate;
            const auto amplitude = time < 0.24 ? (burst ? 0.27 : 0.0) : 0.02;
            const auto phase = 2.0 * std::numbers::pi * 400.0 * time;
            const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f })[0];
            const auto basis = std::polar(1.0, -phase);
            if (time >= 0.18 && time < 0.22)
                peaks[0] += static_cast<double>(output) * basis;
            if (time >= 0.27 && time < 0.31)
                peaks[1] += static_cast<double>(output) * basis;
            if (time >= 0.90 && time < 0.94)
                peaks[2] += static_cast<double>(output) * basis;
        }
        return std::array { std::abs(peaks[0]), std::abs(peaks[1]), std::abs(peaks[2]) };
    };
    const auto sagged = supply(100.0f, true);
    const auto rigid = supply(0.0f, true);
    const auto rested = supply(100.0f, false);
    expect(sagged[0] < 0.45 * rigid[0] && sagged[1] < 0.6 * rested[1]
           && std::abs(sagged[2] / rested[2] - 1.0) < 0.01,
           "Filament's compressed supply did not recover after the hard note");

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::tubeSaturationOn)] = 1.0f;
    first[index(Param::tubeSaturationLevel)] = -8.0f;
    auto second = first;
    second[index(Param::tubeSaturationLevel)] = -4.0f;
    second[index(Param::tubeSaturationBias)] = 79.0f;
    second[index(Param::tubeSaturationSag)] = 82.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::tubeSaturation) | slotBit(Slot::tubeSaturation2) };
    Engine engine;
    engine.prepare(48000);
    TubeSaturation primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.20f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Filament's rack instances lost their independent settings, stereo separation or timing");
}

void tapeSaturationDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, third; };
        auto values = defaults();
        values[index(Param::tapeSaturationLevel)] = 0.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            TapeSaturation pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Oxide leaked or produced non-finite audio");
                if (i >= 3 * rate / 10)
                {
                    fundamental += static_cast<double>(output[0]) * std::polar(1.0, -phase);
                    third += static_cast<double>(output[0]) * std::polar(1.0, -3.0 * phase);
                }
            }
            return Response { 20.0 * std::log10(std::abs(fundamental) * 10.0 / (rate * amplitude)),
                              std::abs(third / fundamental) };
        };
        const auto quiet = measure(440.0, 0.012);
        const auto loud = measure(440.0, 0.48);
        expect(quiet.third < 0.003 && loud.third > 0.09 && quiet.gainDb - loud.gainDb > 1.5,
               "Oxide did not compress louder signals and add odd harmonics");
        values[index(Param::tapeSaturationDrive)] = 0.0f;
        const auto lowDrive = measure(440.0, 0.12);
        values[index(Param::tapeSaturationDrive)] = 100.0f;
        const auto highDrive = measure(440.0, 0.12);
        expect(highDrive.gainDb - lowDrive.gainDb > 18.0 && highDrive.third > 0.10,
               "Oxide's Drive did not raise the recording level into saturation");
        values[index(Param::tapeSaturationDrive)] = 40.0f;
        values[index(Param::tapeSaturationBump)] = 0.0f;
        const auto flatBass = measure(95.0, 0.002).gainDb;
        const auto flatMid = measure(1000.0, 0.002).gainDb;
        values[index(Param::tapeSaturationBump)] = 8.0f;
        expect(std::abs(measure(95.0, 0.002).gainDb - flatBass - 8.0) < 0.1
               && std::abs(measure(1000.0, 0.002).gainDb - flatMid) < 0.2,
               "Oxide's Bump did not selectively boost the low end");
        values[index(Param::tapeSaturationWear)] = 0.0f;
        const auto freshHigh = measure(5500.0, 0.002).gainDb;
        const auto freshBass = measure(120.0, 0.002).gainDb;
        values[index(Param::tapeSaturationWear)] = 100.0f;
        expect(freshHigh - measure(5500.0, 0.002).gainDb > 6.5
               && std::abs(freshBass - measure(120.0, 0.002).gainDb) < 0.1,
               "Oxide's Wear did not soften the high end while preserving bass");

        TapeSaturation pedal;
        pedal.prepare(rate);
        auto historyValues = defaults();
        historyValues[index(Param::tapeSaturationLevel)] = 0.0f;
        pedal.configure(historyValues, true);
        for (unsigned i = 0; i < rate / 800; ++i)
            pedal.process({ 0.32f, -0.32f });
        Stereo idle {};
        for (unsigned i = 0; i < rate / 2; ++i)
            idle = pedal.process({});
        expect(std::abs(idle[0]) < 2.0e-6f && std::abs(idle[1]) < 2.0e-6f,
               "Oxide's output coupling did not remove the resting offset");
        auto historyDifference = 0.0f;
        for (unsigned i = 0; i < rate / 20; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * 95.0 * i / rate;
            const auto input = static_cast<float>(0.028 * std::sin(phase));
            const auto output = pedal.process({ input, input });
            historyDifference = std::max(historyDifference, std::abs(output[0] - output[1]));
        }
        expect(historyDifference > 0.003f, "Oxide's previous recording polarity did not affect the next quiet note");
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::tapeSaturationOn)] = 1.0f;
    first[index(Param::tapeSaturationDrive)] = 55.0f;
    first[index(Param::tapeSaturationLevel)] = -6.0f;
    auto second = first;
    second[index(Param::tapeSaturationBump)] = 7.0f;
    second[index(Param::tapeSaturationWear)] = 93.0f;
    second[index(Param::tapeSaturationLevel)] = -4.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::tapeSaturation) | slotBit(Slot::tapeSaturation2) };
    Engine engine;
    engine.prepare(48000);
    TapeSaturation primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.20f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Oxide's rack instances lost their independent settings, stereo separation or timing");
}

void cleanCrunchDriveDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, second, third; };
        auto values = defaults();
        values[index(Param::cleanCrunchLevel)] = 0.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            CleanCrunchDrive pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Daybreak leaked or produced non-finite audio");
                if (i >= 3 * rate / 10)
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(output[0]) * std::polar(1.0, -(j + 1.0) * phase);
            }
            return Response { 20.0 * std::log10(std::abs(harmonics[0]) * 10.0 / (rate * amplitude)),
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]) };
        };
        const auto soft = measure(440.0, 0.021);
        const auto hard = measure(440.0, 0.43);
        expect(soft.second < 0.001 && soft.third < 0.001 && hard.second > 0.02 && hard.third > 0.11
               && soft.gainDb - hard.gainDb > 2.3,
               "Daybreak did not keep quiet notes clean and compress harder attacks");

        values[index(Param::cleanCrunchHeadroom)] = 0.0f;
        const auto limited = measure(440.0, 0.23);
        const auto limitedSoft = measure(440.0, 0.021);
        values[index(Param::cleanCrunchHeadroom)] = 100.0f;
        const auto open = measure(440.0, 0.23);
        expect(limited.third > 0.11 && open.third < 0.001 && open.gainDb - limited.gainDb > 3.5
               && std::abs(measure(440.0, 0.021).gainDb - limitedSoft.gainDb) < 0.01,
               "Daybreak's Headroom did not shift the onset of clipping independently of clean gain");

        values[index(Param::cleanCrunchDrive)] = 0.0f;
        const auto lowDriveBass = measure(80.0, 0.002).gainDb;
        const auto lowDriveMid = measure(900.0, 0.002).gainDb;
        values[index(Param::cleanCrunchDrive)] = 100.0f;
        const auto bassBoost = measure(80.0, 0.002).gainDb - lowDriveBass;
        const auto midBoost = measure(900.0, 0.002).gainDb - lowDriveMid;
        expect(bassBoost > 14.0 && midBoost - bassBoost > 5.0,
               "Daybreak's Drive did not apply less feedback gain to bass than mids");

        values[index(Param::cleanCrunchTone)] = 0.0f;
        const auto darkHigh = measure(5200.0, 0.002).gainDb;
        const auto darkBass = measure(100.0, 0.002).gainDb;
        values[index(Param::cleanCrunchTone)] = 100.0f;
        expect(measure(5200.0, 0.002).gainDb - darkHigh > 9.0
               && std::abs(measure(100.0, 0.002).gainDb - darkBass) < 0.1,
               "Daybreak's Tone did not control treble independently of bass");
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::cleanCrunchOn)] = 1.0f;
    first[index(Param::cleanCrunchLevel)] = -6.0f;
    auto second = first;
    second[index(Param::cleanCrunchHeadroom)] = 19.0f;
    second[index(Param::cleanCrunchTone)] = 75.0f;
    second[index(Param::cleanCrunchLevel)] = -9.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::cleanCrunch) | slotBit(Slot::cleanCrunch2) };
    Engine engine;
    engine.prepare(48000);
    CleanCrunchDrive primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.36f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Daybreak's rack instances lost their independent settings, stereo separation or timing");
}

void opticalCompressorDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::optoMix)] = 100.0f;
        values[index(Param::optoMakeup)] = 0.0f;
        const auto probe = [&](double burst, float attack, float threshold)
        {
            OpticalCompressor pedal;
            pedal.prepare(rate);
            values[index(Param::optoAttack)] = attack;
            values[index(Param::optoThreshold)] = threshold;
            pedal.configure(values, true);
            auto frame = 0u;
            const auto hold = [&](double seconds, float peak)
            {
                const auto count = static_cast<unsigned>(std::round(seconds * rate));
                for (unsigned i = 0; i < count; ++i, ++frame)
                {
                    const auto phase = 2.0 * std::numbers::pi * 500.0 * frame / rate;
                    const auto input = static_cast<float>(peak * std::sin(phase));
                    const auto output = pedal.process({ input, -0.25f * input });
                    expect(std::isfinite(output[0]) && output[1] == -0.25f * output[0],
                           "Phosphor did not share gain between stereo channels");
                }
                return pedal.gainReduction();
            };
            return std::array { hold(0.12, 0.015f), hold(0.02, 0.42f), hold(burst - 0.02, 0.42f),
                                hold(0.08, 0.015f), hold(0.20, 0.015f), hold(3.4, 0.015f) };
        };
        const auto brief = probe(0.035, 10.0f, -22.0f);
        const auto sustained = probe(2.0, 10.0f, -22.0f);
        const auto fast = probe(0.02, 3.0f, -22.0f);
        const auto slow = probe(0.02, 40.0f, -22.0f);
        const auto raised = probe(2.0, 10.0f, -13.0f);
        expect(sustained[0] == 0.0f && sustained[2] > 10.0f && raised[2] < 4.0f,
               "Phosphor's Threshold did not separate quiet and loud notes");
        expect(fast[1] > 6.5f && slow[1] < 3.0f, "Phosphor's Attack did not change early gain reduction");
        expect(sustained[2] - sustained[3] > 4.0f && sustained[4] > 2.9f
               && brief[4] < 0.7f && sustained[5] < 0.2f,
               "Phosphor did not recover quickly at first and hold a longer tail after sustained reduction");

        OpticalCompressor wet, blend, dry;
        for (auto* pedal : { &wet, &blend, &dry })
            pedal->prepare(rate);
        values[index(Param::optoThreshold)] = -30.0f;
        wet.configure(values, true);
        values[index(Param::optoMix)] = 0.0f;
        dry.configure(values, true);
        values[index(Param::optoMix)] = 30.0f;
        values[index(Param::optoMakeup)] = 6.0f;
        blend.configure(values, true);
        for (unsigned i = 0; i < rate / 20; ++i)
        {
            constexpr Stereo input { 0.25f, -0.45f };
            const auto compressed = wet.process(input);
            const auto parallel = blend.process(input);
            const auto unprocessed = dry.process(input);
            const auto output = std::lerp(input[1], compressed[1], 0.3f) * dbToGain(6.0f);
            expect(unprocessed == input && compressed[1] <= 0.0f && std::abs(parallel[1] - output) < 1.0e-6f,
                   "Phosphor's Mix or Makeup did not preserve the parallel signal levels");
        }
    }

    Engine engine;
    engine.prepare(48000);
    auto first = defaults();
    first[index(Param::optoOn)] = 1.0f;
    first[index(Param::optoThreshold)] = -31.0f;
    auto second = first;
    second[index(Param::optoThreshold)] = -16.0f;
    second[index(Param::optoMix)] = 0.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::opticalCompressor) | slotBit(Slot::opticalCompressor2) };
    std::array<float, 512> left {}, right {};
    const auto render = [&](bool hostBypass = false)
    {
        left.fill(0.42f);
        right.fill(-0.11f);
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                           chain.renderValues(second, true), chain.order, 120.0, hostBypass);
    };
    for (int block = 0; block < 180; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor) > 17.0f
           && engine.dynamicsMeterDb(Slot::opticalCompressor2) < 4.0f,
           "Phosphor's two meter readings did not reflect independent rack settings");
    first[index(Param::optoOn)] = 0.0f;
    for (int block = 0; block < 120; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor) == 0.0f
           && engine.dynamicsMeterDb(Slot::opticalCompressor2) > 5.0f,
           "Phosphor's footswitch did not clear only its own meter");
    render(true);
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor2) == 0.0f,
           "Host bypass did not clear Phosphor's meter");
}

void fetCompressorDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Reading { float reduction, output; };
        auto values = defaults();
        values[index(Param::fetMix)] = 100.0f;
        values[index(Param::fetMakeup)] = 0.0f;
        values[index(Param::fetThreshold)] = -25.0f;
        const auto probe = [&](float ratio, float attack, float release, float loud)
        {
            FetCompressor pedal;
            pedal.prepare(rate);
            values[index(Param::fetRatio)] = ratio;
            values[index(Param::fetAttack)] = attack;
            values[index(Param::fetRelease)] = release;
            pedal.configure(values, true);
            const auto hold = [&](double duration, float level)
            {
                Stereo output {};
                const auto count = static_cast<unsigned>(std::round(rate * duration));
                for (unsigned i = 0; i < count; ++i)
                {
                    output = pedal.process({ level, -level });
                    expect(std::isfinite(output[0]) && output[1] == -output[0],
                           "Latch did not apply linked stereo gain");
                }
                return Reading { pedal.gainReduction(), output[0] };
            };
            return std::array { hold(0.15, 0.015f), hold(0.0005, loud), hold(0.20, loud), hold(0.05, 0.015f) };
        };
        const auto fast = probe(20.0f, 0.05f, 35.0f, 0.5f);
        const auto slowAttack = probe(20.0f, 3.0f, 35.0f, 0.5f);
        const auto slowRelease = probe(20.0f, 0.05f, 750.0f, 0.5f);
        expect(fast[0].reduction == 0.0f && fast[1].reduction > 17.0f && slowAttack[1].reduction < 3.0f
               && std::abs(fast[2].reduction - slowAttack[2].reduction) < 0.05f,
               "Latch's Attack did not catch transients independently of settled gain");
        expect(fast[3].reduction < 4.6f && slowRelease[3].reduction > 16.5f,
               "Latch's Release did not change gain recovery");
        const auto outputIncrease = [&](float ratio)
        {
            const auto low = probe(ratio, 0.35f, 95.0f, 0.20f)[2].output;
            const auto high = probe(ratio, 0.35f, 95.0f, 0.70f)[2].output;
            return 20.0f * std::log10(high / low);
        };
        expect(std::abs(outputIncrease(2.0f) - 5.44f) < 0.2f && std::abs(outputIncrease(8.0f) - 1.36f) < 0.1f,
               "Latch's feedback loop did not settle to the selected compression ratio");
        const auto unity = probe(1.0f, 0.35f, 95.0f, 0.5f);
        expect(unity[2].reduction == 0.0f && unity[2].output == 0.5f,
               "Latch's unity ratio did not pass the input unchanged");

        FetCompressor wet, blend, dry;
        for (auto* pedal : { &wet, &blend, &dry })
            pedal->prepare(rate);
        values = defaults();
        values[index(Param::fetThreshold)] = -30.0f;
        values[index(Param::fetMakeup)] = 0.0f;
        values[index(Param::fetMix)] = 100.0f;
        wet.configure(values, true);
        values[index(Param::fetMix)] = 0.0f;
        dry.configure(values, true);
        values[index(Param::fetMix)] = 30.0f;
        values[index(Param::fetMakeup)] = 6.0f;
        blend.configure(values, true);
        const auto makeup = dbToGain(6.0f);
        for (unsigned i = 0; i < rate / 20; ++i)
        {
            constexpr Stereo input { 0.25f, -0.45f };
            const auto compressed = wet.process(input);
            const auto parallel = blend.process(input);
            const auto unprocessed = dry.process(input);
            const auto expected = std::lerp(input[1], compressed[1], 0.3f) * makeup;
            expect(unprocessed == input && std::abs(parallel[1] - expected) < 1.0e-6f,
                   "Latch's Mix or Makeup did not preserve the parallel signal levels");
        }
    }

    Engine engine;
    engine.prepare(48000);
    auto first = defaults();
    first[index(Param::optoOn)] = 1.0f;
    first[index(Param::optoThreshold)] = -25.0f;
    first[index(Param::optoMix)] = 0.0f;
    first[index(Param::optoMakeup)] = 0.0f;
    first[index(Param::fetOn)] = 1.0f;
    first[index(Param::fetThreshold)] = -31.0f;
    auto second = first;
    second[index(Param::fetThreshold)] = -15.0f;
    const RackChain chain { defaultRackOrder,
                            slotBit(Slot::opticalCompressor) | slotBit(Slot::fetCompressor) | slotBit(Slot::fetCompressor2) };
    std::array<float, 512> left {}, right {};
    const auto render = [&](bool hostBypass = false)
    {
        left.fill(0.42f);
        right.fill(-0.11f);
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                           chain.renderValues(second, true), chain.order, 120.0, hostBypass);
    };
    for (int block = 0; block < 180; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor) > 12.0f
           && engine.dynamicsMeterDb(Slot::fetCompressor) > 17.0f
           && engine.dynamicsMeterDb(Slot::fetCompressor2) < 2.0f,
           "Latch's per-slot meter readings interfered with another compressor");
    first[index(Param::fetOn)] = 0.0f;
    for (int block = 0; block < 75; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::fetCompressor) == 0.0f && engine.dynamicsMeterDb(Slot::fetCompressor2) > 5.0f,
           "Latch's footswitch did not clear only its own meter");
    render(true);
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor) == 0.0f && engine.dynamicsMeterDb(Slot::fetCompressor2) == 0.0f,
           "Host bypass did not clear both compressor meters");
}

void guitarSustainerDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::sustainAmount)] = 100.0f;
        const auto measure = [&](float floor, float bloom, float input, double seconds)
        {
            GuitarSustainer pedal;
            pedal.prepare(rate);
            values[index(Param::sustainFloor)] = floor;
            values[index(Param::sustainBloom)] = bloom;
            pedal.configure(values, true);
            const auto frames = static_cast<unsigned>(std::round(rate * seconds));
            for (unsigned i = 0; i < frames; ++i)
                pedal.process({ input, -0.25f * input });
            const auto boost = pedal.gainBoost();
            constexpr Stereo pick { 0.45f, -0.21f };
            expect(pedal.process(pick) == pick && pedal.gainBoost() == 0.0f,
                   "Longleaf carried the previous note's gain boost into a hard pick");
            return boost;
        };
        const auto below = measure(-48.0f, 95.0f, 0.0012f, 0.8);
        const auto near = measure(-66.0f, 95.0f, 0.0012f, 0.8);
        const auto above = measure(-80.0f, 95.0f, 0.0012f, 0.8);
        expect(below == 0.0f && near > 8.0f && near < 9.0f && above > 21.5f && above <= 22.0f,
               "Longleaf's Floor did not taper boost smoothly between quiet input and a dying note");
        expect(measure(-66.0f, 20.0f, 0.008f, 0.05) > 19.0f
               && measure(-66.0f, 420.0f, 0.008f, 0.05) < 3.0f,
               "Longleaf's Bloom did not change how quickly the tail gained level");

        GuitarSustainer pedal, zero;
        pedal.prepare(rate);
        zero.prepare(rate);
        auto neutral = defaults();
        neutral[index(Param::sustainAmount)] = 0.0f;
        zero.configure(neutral, true);
        unsigned lastDry = 0, lastWet = 0;
        for (unsigned i = 0; i < rate * 3; ++i)
        {
            const auto time = static_cast<double>(i) / rate;
            const auto phase = 2.0 * std::numbers::pi * 220.0 * time;
            const auto sample = static_cast<float>(0.42 * std::exp(-time / 0.28) * std::sin(phase));
            const Stereo input { sample, -0.25f * sample };
            const auto output = pedal.process(input);
            expect(std::isfinite(output[0]) && output[1] == -0.25f * output[0]
                   && std::abs(output[0]) >= std::abs(sample) && zero.process(input) == input,
                   "Longleaf cut a fading note, changed stereo balance, or altered the zero-Sustain path");
            if (std::abs(sample) > 0.01f)
                lastDry = i;
            if (std::abs(output[0]) > 0.01f)
                lastWet = i;
        }
        expect(lastWet > lastDry + static_cast<unsigned>(0.34 * rate) && pedal.gainBoost() < 0.01f,
               "Longleaf did not extend a note and then return to unity when it ended");

        neutral[index(Param::sustainLevel)] = -6.0f;
        zero.configure(neutral, true);
        expect(std::abs(zero.process({ 0.5f, 0.0f })[0] - 0.5f * dbToGain(-6.0f)) < 1.0e-6f,
               "Longleaf's Level was coupled to its Sustain control");
    }

    Engine engine;
    engine.prepare(48000);
    auto first = defaults();
    first[index(Param::sustainOn)] = 1.0f;
    first[index(Param::sustainAmount)] = 80.0f;
    first[index(Param::sustainBloom)] = 20.0f;
    auto second = first;
    second[index(Param::sustainFloor)] = -32.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::guitarSustainer) | slotBit(Slot::guitarSustainer2) };
    std::array<float, 512> left {}, right {};
    const auto render = [&](bool hostBypass = false)
    {
        left.fill(0.012f);
        right.fill(-0.003f);
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                           chain.renderValues(second, true), chain.order, 120.0, hostBypass);
    };
    for (int block = 0; block < 80; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::guitarSustainer) > 14.0f
           && engine.dynamicsMeterDb(Slot::guitarSustainer2) < 2.0f,
           "Longleaf's duplicate did not publish its own boost");
    first[index(Param::sustainOn)] = 0.0f;
    second[index(Param::sustainFloor)] = -75.0f;
    for (int block = 0; block < 80; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::guitarSustainer) == 0.0f && engine.dynamicsMeterDb(Slot::guitarSustainer2) > 14.0f,
           "Longleaf's footswitch did not clear only its own meter");
    render(true);
    expect(engine.dynamicsMeterDb(Slot::guitarSustainer2) == 0.0f, "Host bypass did not clear Longleaf's meter");
}

void convolutionReverbReplacement()
{
    using namespace cyfrin;
    auto settings = defaults();
    settings[index(Param::output)] = 0;
    settings[index(Param::protection)] = 0;
    settings[index(Param::convolutionReverbOn)] = 1;
    settings[index(Param::convolutionReverbMix)] = 50;
    settings[index(Param::convolutionReverbPreDelay)] = 0;
    settings[index(Param::convolutionReverbDiffusion)] = 0;

    constexpr unsigned rate = 48000;
    Engine engine;
    Engine::RigAssets assets;
    assets.reverbs[0] = Engine::prepareReverb(rate, Wave { rate, { 0.8f }, {} });
    assets.reverbs[1] = Engine::prepareReverb(rate, Wave { rate, { 0.4f }, {} });
    engine.prepareRig(rate, std::move(assets));
    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(Slot::convolutionReverb) | slotBit(Slot::convolutionReverb2) });
    auto duplicate = settings;
    duplicate[index(Param::convolutionReverbMix)] = 0;
    const auto render = [&engine, &routing, &settings, &duplicate](auto& samples)
    {
        engine.processRack(samples.data(), nullptr, samples.size(), settings, duplicate, routing.audioPlayback(), 120, false);
    };
    std::array<float, 2048> block {};
    constexpr auto firstReflection = Engine::latency + ConvolutionReverb::latency;
    block[0] = 0.5f;
    render(block);
    expect(block[Engine::latency] == 0.25f && block[firstReflection] > 0.1f,
           "The convolution reverb delayed the dry path or chose the wrong initial IR");

    engine.publishReverb(Engine::prepareReverb(rate, Wave { rate, { -0.8f }, {} }), Slot::convolutionReverb);
    block.fill(0);
    render(block);
    block.fill(0);
    block[0] = 0.5f;
    render(block);
    expect(block[Engine::latency] == 0.25f && block[firstReflection] < -0.1f,
           "The replacement reverb IR shifted the dry path or was not applied to the requested slot");

    settings[index(Param::convolutionReverbMix)] = 0;
    duplicate[index(Param::convolutionReverbMix)] = 50;
    for (int blockIndex = 0; blockIndex < 8; ++blockIndex)
    {
        block.fill(0);
        render(block);
    }
    block.fill(0);
    block[0] = 0.5f;
    render(block);
    expect(block[firstReflection] > 0.05f, "Replacing the original reverb IR overwrote the duplicate's IR");
}

void delayHistoryReset()
{
    using namespace cyfrin;
    DelayLine used, fresh;
    used.prepare(8);
    fresh.prepare(8);
    for (int i = 0; i < 21; ++i)
        used.push(20.0f + static_cast<float>(i));
    used.reset();
    for (int i = 0; i < 21; ++i)
    {
        expect(used.read(0) == fresh.read(0) && used.read(3.25f) == fresh.read(3.25f)
               && used.read(8) == fresh.read(8)
               && used.readCubic(1.25f) == fresh.readCubic(1.25f)
               && used.readCubic(5.5f) == fresh.readCubic(5.5f),
               "A cleared delay read stale samples from the unwritten part of its ring");
        used.push(static_cast<float>(i));
        fresh.push(static_cast<float>(i));
    }
}

void checkSpillover(cyfrin::Effect effect, cyfrin::Values values)
{
    using namespace cyfrin;
    constexpr int history = 4800; // 100 ms at 48 kHz.
    constexpr std::size_t bypassFrame = 1000;
    constexpr std::size_t postBypassNote = 12000;
    constexpr std::size_t frames = 4 * history + Engine::latency;
    constexpr Stereo secondNote { 0.13f, -0.03f };
    const auto slot = primarySlot(effect);
    const auto on = effectSwitches[static_cast<std::size_t>(effect)];
    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(slot) });
    values[index(Param::output)] = 0;
    values[index(on)] = 1;
    auto bypassed = values;
    bypassed[index(on)] = 0;

    Engine reference, underTest;
    reference.prepare(48000);
    underTest.prepare(48000);
    std::vector<float> expectedLeft(frames), expectedRight(frames), actualLeft(frames), actualRight(frames);
    expectedLeft[0] = actualLeft[0] = 0.25f;
    expectedRight[0] = actualRight[0] = 0.15f;
    actualLeft[postBypassNote] = secondNote[0];
    actualRight[postBypassNote] = secondNote[1];
    const auto playback = routing.audioPlayback();
    reference.processRack(expectedLeft.data(), expectedRight.data(), frames, values, {}, playback, 120, false);
    underTest.processRack(actualLeft.data(), actualRight.data(), bypassFrame, values, {}, playback, 120, false);
    underTest.processRack(actualLeft.data() + bypassFrame, actualRight.data() + bypassFrame, frames - bypassFrame,
                          bypassed, {}, playback, 120, false);

    const auto dryFrame = postBypassNote + Engine::latency;
    expectedLeft[dryFrame] += secondNote[0];
    expectedRight[dryFrame] += secondNote[1];
    expect(std::any_of(expectedLeft.begin() + bypassFrame, expectedLeft.begin() + postBypassNote,
                       [](float sample) { return std::abs(sample) > 0.001f; }),
           "The spillover fixture lacked an audible tail");
    for (std::size_t frame = 0; frame < frames; ++frame)
        expect(std::abs(actualLeft[frame] - expectedLeft[frame]) < 1.0e-6f
               && std::abs(actualRight[frame] - expectedRight[frame]) < 1.0e-6f,
               "Bypass cut existing echoes, captured a new note, or changed dry latency");

    // Remove while the previous impulse still has feedback in the line.
    for (const auto undoBeforeRender : { false, true })
    {
        SignalRouting edits;
        edits.restore({ defaultRackOrder, slotBit(slot) });
        Engine engine;
        engine.prepare(48000);
        std::array<float, history + Engine::latency + 64> seed {};
        seed[0] = 0.25f;
        engine.processRack(seed.data(), nullptr, seed.size(), values, {}, edits.audioPlayback(), 120, false);
        expect(edits.remove(slot), "The effect could not be removed");
        if (undoBeforeRender)
            expect(edits.undo(), "The effect could not be restored before the audio thread read the edit");

        std::array<float, 3 * history> silence {};
        engine.processRack(silence.data(), nullptr, silence.size(), values, {}, edits.audioPlayback(), 120, false);
        expect(std::all_of(silence.begin() + 512, silence.end(), [](float sample) { return sample == 0; }),
               "A removed or immediately restored effect kept its previous feedback history");
        if (!undoBeforeRender)
        {
            expect(edits.undo(), "The effect could not be restored after clean removal");
            silence.fill(0);
            engine.processRack(silence.data(), nullptr, silence.size(), values, {}, edits.audioPlayback(), 120, false);
            expect(std::all_of(silence.begin(), silence.end(), [](float sample) { return sample == 0; }),
                   "Reinserting an effect revived its removed tail");
        }
    }
}

void spillover()
{
    using namespace cyfrin;
    struct DelayControls
    {
        Effect effect;
        Param time, feedback, mix;
    };
    constexpr std::array delays {
        DelayControls { Effect::delay, Param::delayTime, Param::delayFeedback, Param::delayMix },
        DelayControls { Effect::bucketBrigade, Param::bbdTime, Param::bbdFeedback, Param::bbdMix },
        DelayControls { Effect::tapeEcho, Param::tapeTime, Param::tapeFeedback, Param::tapeMix },
        DelayControls { Effect::pingPong, Param::pingPongTime, Param::pingPongFeedback, Param::pingPongMix },
        DelayControls { Effect::reverseDelay, Param::reverseTime, Param::reverseFeedback, Param::reverseMix },
        DelayControls { Effect::multiTap, Param::multiTapTime, Param::multiTapFeedback, Param::multiTapMix },
        DelayControls { Effect::duckingDelay, Param::duckingTime, Param::duckingFeedback, Param::duckingMix },
        DelayControls { Effect::modulatedDelay, Param::modDelayTime, Param::modDelayFeedback, Param::modDelayMix },
        DelayControls { Effect::shimmerDelay, Param::shimmerTime, Param::shimmerFeedback, Param::shimmerMix }
    };
    for (const auto& controls : delays)
    {
        auto values = defaults();
        values[index(Param::bbdModulation)] = 0;
        values[index(Param::tapeWow)] = values[index(Param::tapeFlutter)] = 0;
        values[index(controls.time)] = 100;
        values[index(controls.feedback)] = 55;
        values[index(controls.mix)] = 50;
        checkSpillover(controls.effect, values);
    }

    auto room = defaults();
    room[index(Param::roomPreDelay)] = 50;
    room[index(Param::roomDecay)] = 0.8f;
    room[index(Param::roomMix)] = 50;
    checkSpillover(Effect::roomReverb, room);

    auto plate = defaults();
    plate[index(Param::platePreDelay)] = 50;
    plate[index(Param::plateMix)] = 50;
    checkSpillover(Effect::plateReverb, plate);

    auto spring = defaults();
    spring[index(Param::springPreDelay)] = 50;
    spring[index(Param::springMix)] = 50;
    checkSpillover(Effect::springReverb, spring);

    auto chamber = defaults();
    chamber[index(Param::chamberPreDelay)] = 50;
    chamber[index(Param::chamberMix)] = 50;
    checkSpillover(Effect::chamberReverb, chamber);

    auto cathedral = defaults();
    cathedral[index(Param::cathedralPreDelay)] = 50;
    cathedral[index(Param::cathedralMix)] = 75;
    checkSpillover(Effect::cathedralReverb, cathedral);

    auto ambient = defaults();
    ambient[index(Param::ambientPreDelay)] = 35;
    ambient[index(Param::ambientSize)] = 60;
    ambient[index(Param::ambientMix)] = 80;
    checkSpillover(Effect::ambientReverb, ambient);

    auto shimmerReverb = defaults();
    shimmerReverb[index(Param::shimmerReverbPreDelay)] = 50;
    shimmerReverb[index(Param::shimmerReverbMix)] = 75;
    checkSpillover(Effect::shimmerReverb, shimmerReverb);

    auto reverseReverb = defaults();
    reverseReverb[index(Param::reverseReverbLength)] = 120;
    reverseReverb[index(Param::reverseReverbMix)] = 75;
    checkSpillover(Effect::reverseReverb, reverseReverb);

    auto convolution = defaults();
    convolution[index(Param::convolutionReverbPreDelay)] = 50;
    convolution[index(Param::convolutionReverbMix)] = 75;
    checkSpillover(Effect::convolutionReverb, convolution);
}

void chorusDsp()
{
    using namespace cyfrin;
    DelayLine line;
    line.prepare(8);
    for (auto i = 0; i < 21; ++i)
        line.push(static_cast<float>(i));
    expect(line.readCubic(2.25f) == 18.75f && line.readCubic(5.5f) == 15.5f,
           "Cubic delay interpolation did not preserve a linear ramp across the ring wrap");

    auto values = defaults();
    values[index(Param::chorusDepth)] = 0;
    values[index(Param::chorusMix)] = 100;
    StereoChorus fixed;
    fixed.prepare(48000);
    fixed.configure(values, true);
    for (auto i = 0; i < 1500; ++i)
    {
        const auto result = fixed.process({ i == 0 ? 0.5f : 0.0f, 0.0f });
        expect(result[1] == 0, "The chorus leaked left input into its right delay line");
        if (i < 672)
            expect(result[0] == 0, "A fixed chorus tap arrived before 14 ms");
        else if (i == 672)
            expect(result[0] > 0.2f, "The chorus did not produce its tap at 14 ms");
    }

    for (const auto rate : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        StereoChorus mono, stereo;
        mono.prepare(rate);
        stereo.prepare(rate);
        values[index(Param::chorusRate)] = 6;
        values[index(Param::chorusDepth)] = 100;
        values[index(Param::chorusWidth)] = 0;
        mono.configure(values, true);
        values[index(Param::chorusWidth)] = 100;
        stereo.configure(values, true);
        float difference = 0, prior = 0;
        for (auto i = 0; i < 8192; ++i)
        {
            if (i == 4096)
            {
                values[index(Param::chorusRate)] = 0.1f;
                values[index(Param::chorusWidth)] = 7;
                values[index(Param::chorusDepth)] = 25;
                stereo.configure(values, false);
            }
            const auto source = 0.35f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 257.0 * i / rate));
            const auto centred = mono.process({ source, source });
            const auto spread = stereo.process({ source, source });
            expect(centred[0] == centred[1], "Zero chorus Width did not align the two modulation phases");
            expect(std::isfinite(spread[0]) && std::isfinite(spread[1]) && std::abs(spread[0] - prior) < 0.15f,
                   "Modulation or automation produced a discontinuity");
            if (i < 4096)
                difference += std::abs(spread[0] - spread[1]);
            prior = spread[0];
        }
        expect(difference > 1.0f, "Full chorus Width did not create stereo motion");
    }
}

void flangerDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::flangerDepth)] = 0;
    values[index(Param::flangerMix)] = 100;
    const auto atFeedback = [&](float feedback)
    {
        StereoFlanger flanger;
        flanger.prepare(48000);
        values[index(Param::flangerFeedback)] = feedback;
        flanger.configure(values, true);
        std::array<float, 400> impulse {};
        for (std::size_t i = 0; i < impulse.size(); ++i)
        {
            const auto output = flanger.process({ i == 0 ? 0.5f : 0.0f, 0.0f });
            expect(output[1] == 0.0f, "Flanger feedback leaked into the other channel");
            impulse[i] = output[0];
        }
        return impulse;
    };
    const auto noFeedback = atFeedback(0);
    const auto positive = atFeedback(70);
    const auto negative = atFeedback(-70);
    expect(std::all_of(noFeedback.begin(), noFeedback.begin() + 144, [](float sample) { return sample == 0.0f; })
           && noFeedback[144] > 0.2f, "The fixed flanger tap did not arrive at 3 ms");
    expect(positive[288] > noFeedback[288] + 0.08f && negative[288] < noFeedback[288] - 0.08f,
           "Flanger regeneration did not follow the feedback sign");

    values[index(Param::flangerMix)] = 50;
    values[index(Param::flangerFeedback)] = 0;
    const auto response = [&](double hertz)
    {
        StereoFlanger flanger;
        flanger.prepare(48000);
        flanger.configure(values, true);
        double energy = 0;
        for (int i = 0; i < 12000; ++i)
        {
            const auto source = static_cast<float>(0.2 * std::sin(2.0 * std::numbers::pi * hertz * i / 48000.0));
            const auto output = flanger.process({ source, source })[0];
            if (i >= 6000)
                energy += static_cast<double>(output) * output;
        }
        return energy;
    };
    expect(response(500.0 / 3.0) < response(1000.0 / 3.0) * 0.16,
           "Equal wet and dry levels did not form the expected comb-filter notch");

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        StereoFlanger flanger;
        flanger.prepare(rate);
        values[index(Param::flangerRate)] = 4;
        values[index(Param::flangerDepth)] = 100;
        values[index(Param::flangerWidth)] = 100;
        values[index(Param::flangerFeedback)] = 70;
        flanger.configure(values, true);
        const auto frames = static_cast<int>(rate * 0.25);
        float stereoEnergy = 0;
        for (int i = 0; i < 3 * frames; ++i)
        {
            if (i == frames / 2)
            {
                values[index(Param::flangerFeedback)] = -70;
                flanger.configure(values, false);
            }
            const auto source = i < frames ? static_cast<float>(0.2 * std::sin(0.024 * i)) : 0.0f;
            const auto output = flanger.process({ source, source });
            expect(std::isfinite(output[0]) && std::isfinite(output[1])
                   && std::abs(output[0]) < 1.2f && std::abs(output[1]) < 1.2f,
                   "Modulated flanger feedback became unstable during automation");
            if (i < frames)
                stereoEnergy += std::abs(output[0] - output[1]);
            if (i >= 2 * frames)
                expect(std::abs(output[0]) < 0.001f && std::abs(output[1]) < 0.001f,
                       "Flanger feedback did not decay when the input stopped");
        }
        expect(stereoEnergy > 1.0f, "The flanger did not create stereo motion");
    }
}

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

void referenceRigs()
{
    for (unsigned rate : { 44100u, 48000u, 88200u, 96000u })
    {
        for (const auto& preset : cyfrin::factoryPresets())
        {
            cyfrin::Engine engine;
            engine.prepare(rate);
            std::vector<float> left(rate / 2), right(left.size());
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                const auto angle = 2.0 * std::numbers::pi * 196.0 * static_cast<double>(i) / rate;
                left[i] = right[i] = static_cast<float>(0.15 * (std::sin(angle) + 0.26 * std::sin(3.0 * angle)));
            }
            const auto dry = left;
            auto order = cyfrin::serialOrder;
            for (std::size_t i = 0; i < left.size();)
            {
                const auto count = std::min(i % 1373 + 32, left.size() - i);
                if (i > left.size() / 2)
                    std::swap(order[0], order[1]);
                engine.process(left.data() + i, right.data() + i, count, preset.values, order);
                i += count;
            }
            float difference = 0, peak = 0, stereo = 0;
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                expect(std::isfinite(left[i]) && std::isfinite(right[i]), "Rig produced invalid samples");
                peak = std::max(peak, std::abs(left[i]));
                difference += std::abs(left[i] - dry[i]);
                stereo += std::abs(left[i] - right[i]);
            }
            expect(peak > 0.01f && peak < 0.98f, "Reference rig gain is outside its target");
            expect(difference > 1.0f, "Rig did not process audio");
            if (preset.values[cyfrin::index(cyfrin::Param::delayOn)] > 0.5f)
                expect(stereo > 0.01f, "Stereo rig produced mono audio");
        }
    }
}
void waveRoundTrip()
{
    const auto path = std::filesystem::current_path() / "cyfrin-wave-test.wav";
    const cyfrin::Wave original { 48000, { 0, -0.5f, 0.5f }, { 0, 0.2f, 0 } };
    cyfrin::writeWave(path, original);
    const auto decoded = cyfrin::readWave(path, 4, 1024);
    expect(original.left == decoded.left && original.right == decoded.right, "WAV differs after round-trip");
    bool rejected = false;
    try { (void) cyfrin::readWave(path, 2, 1024); }
    catch (const std::runtime_error&) { rejected = true; }
    std::filesystem::remove(path);
    expect(rejected, "Oversized WAV was accepted");
}
void writeNeuralFixture(const std::filesystem::path& path, std::string_view gearType = {})
{
    std::ofstream model(path);
    model << R"({"version":"0.5.4","architecture":"LSTM","sample_rate":48000,)";
    if (!gearType.empty())
        model << R"("metadata":{"gear_type":")" << gearType << R"("},)";
    model << R"("config":{"input_size":1,"hidden_size":1,"num_layers":1},
        "weights":[0,0,0,0,2,0,0,0,2,-2,0,2,0,0,1,0]})";
}

void neuralCapture()
{
    if (!cyfrin::NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-neural-test.nam";
    writeNeuralFixture(path);

    auto model = cyfrin::NamModel::load(path, 48000);
    auto copy = cyfrin::NamModel::load(path, 48000);
    expect(model->loaded(), "Valid NAM model did not load");
    bool mismatchRejected = false;
    try { (void) cyfrin::NamModel::load(path, 44100); }
    catch (const std::runtime_error&) { mismatchRejected = true; }
    expect(mismatchRejected, "NAM rate mismatch was accepted");
    std::filesystem::remove(path);

    auto values = cyfrin::defaults();
    for (const auto effect : cyfrin::effectSwitches)
        values[cyfrin::index(effect)] = 0;
    values[cyfrin::index(cyfrin::Param::ampOn)] = 1;
    values[cyfrin::index(cyfrin::Param::output)] = 0;
    cyfrin::Engine engine;
    engine.prepare(48000, {}, std::move(model));
    std::array<float, 1024> left {}, right {};
    left[0] = 0.25f;
    engine.process(left.data(), right.data(), left.size(), values);
    expect(left[cyfrin::Engine::latency] > 0.20f && right[cyfrin::Engine::latency] == 0,
           "NAM audio processing or channel separation failed");

    const auto original = left[cyfrin::Engine::latency];
    const auto order = cyfrin::defaultRackOrder;
    const cyfrin::RackChain chain { order, cyfrin::slotBit(cyfrin::Slot::amp2), { 0, 0, 1 } };
    auto duplicate = values;
    duplicate[cyfrin::index(cyfrin::Param::namOutput)] = -6;
    values[cyfrin::index(cyfrin::Param::branchBlend)] = 100;
    cyfrin::Engine::RigAssets assets;
    assets.models[1] = std::move(copy);
    engine.prepareRig(48000, std::move(assets));
    left.fill(0);
    right.fill(0);
    left[0] = 0.25f;
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(values),
                       chain.renderValues(duplicate, true), order, 120, false, chain.renderSection());
    expect(std::abs(left[cyfrin::Engine::latency] - original * std::pow(10.0f, -0.3f)) < 0.0001f
           && right[cyfrin::Engine::latency] == 0,
           "The second amp's NAM capture or output trim was not applied to its branch");
}

void neuralLibraryMetadata()
{
    using namespace cyfrin;
    if (!NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-library-metadata-test.nam";
    writeNeuralFixture(path);
    auto contents = NamFile::read(path);
    std::filesystem::remove(path);
    const auto untagged = NamFile::parse(contents).metadata;
    expect(untagged.name.empty() && untagged.category == NamCategory::unknown && untagged.matchesRate(48000),
           "An untagged capture lacked the default library metadata");

    contents.insert(1, R"("metadata":{"name":"Studio Clean","modeled_by":"Fixture Author","gear_make":"Cyfrin","gear_model":"Vesper","gear_type":"amp_cab"},)");
    const auto tagged = NamFile::parse(contents).metadata;
    expect(tagged.name == "Studio Clean" && tagged.author == "Fixture Author" && tagged.make == "Cyfrin"
           && tagged.model == "Vesper" && tagged.category == NamCategory::ampCab && tagged.includesCabinet()
           && !tagged.matchesRate(44100), "The library failed to read the capture's metadata or compatibility");

    bool rejected = false;
    try { (void) NamFile::parse("{\"architecture\":\"WaveNet\"}"); }
    catch (const std::exception&) { rejected = true; }
    expect(rejected, "The library admitted a capture that the playback backend cannot load");
}

void neuralCalibration()
{
    using namespace cyfrin;
    if (!NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-calibration-test.nam";
    writeNeuralFixture(path);
    const auto fixture = NamFile::read(path);
    std::filesystem::remove(path);
    const auto withMetadata = [&fixture](std::string_view metadata)
    {
        auto source = fixture;
        source.insert(1, "\"metadata\":{" + std::string(metadata) + "},");
        return source;
    };
    const auto calibrated = withMetadata(R"("input_level_dbu":-8,"output_level_dbu":3)");
    const auto inputOnly = withMetadata(R"("input_level_dbu":-8,"output_level_dbu":"3")");
    const auto outputOnly = withMetadata(R"("input_level_dbu":200,"output_level_dbu":3)");
    const auto levels = NamFile::parse(calibrated).metadata.calibration;
    expect(levels.inputDbu == -8.0f && levels.outputDbu == 3.0f
           && levels.inputOffset(-2.0f) == 6.0f && levels.outputOffset(9.0f) == -6.0f,
           "NAM input and output calibration used the wrong analog references or gain directions");
    expect(!NamFile::parse(inputOnly).metadata.calibration.outputDbu
           && !NamFile::parse(outputOnly).metadata.calibration.inputDbu,
           "Invalid optional calibration metadata was used in playback");

    auto raw = defaults();
    for (const auto control : effectSwitches)
        raw[index(control)] = 0.0f;
    raw[index(Param::ampOn)] = 1.0f;
    raw[index(Param::output)] = 0.0f;
    raw[index(Param::namInput)] = -3.0f;
    raw[index(Param::namOutput)] = 2.0f;

    auto enabled = raw;
    enabled[index(Param::namCalibrateInput)] = 1.0f;
    enabled[index(Param::namCalibrateOutput)] = 1.0f;
    enabled[index(Param::namInputReference)] = -2.0f;
    enabled[index(Param::namOutputReference)] = 9.0f;
    auto expected = raw;
    expected[index(Param::namInput)] += 6.0f;
    expected[index(Param::namOutput)] -= 6.0f;

    Engine engine;
    const auto render = [&](std::string_view source, const Values& controls, Slot target)
    {
        {
            std::ofstream capture(path);
            capture << source;
        }
        Engine::RigAssets assets;
        assets.models[bankOf(target)] = NamModel::load(path, 48000);
        std::filesystem::remove(path);
        engine.prepareRig(48000, std::move(assets));
        RackChain chain { defaultRackOrder, slotBit(target) };
        std::array<std::array<float, 768>, 2> audio {};
        for (std::size_t i = 0; i < 64; ++i)
        {
            audio[0][i] = 0.19f * std::cos(0.11f * static_cast<float>(i));
            audio[1][i] = -0.08f * std::cos(0.17f * static_cast<float>(i));
        }
        const auto& primary = target == Slot::amp ? controls : raw;
        const auto& duplicate = target == Slot::amp2 ? controls : raw;
        engine.processRack(audio[0].data(), audio[1].data(), audio[0].size(), primary, duplicate, RackPlayback{ chain }, 120, false);
        return audio;
    };

    const auto oldOutput = render(fixture, raw, Slot::amp);
    expect(render(calibrated, raw, Slot::amp) == oldOutput && render(fixture, enabled, Slot::amp) == oldOutput,
           "Capture metadata or a missing calibration field changed the manual level");
    for (const auto slot : { Slot::amp, Slot::amp2 })
    {
        const auto processed = render(calibrated, enabled, slot);
        expect(processed == render(fixture, expected, slot) && processed != oldOutput,
               "NAM calibration did not add to the manual trims in the selected amp slot");
    }
    auto inputExpected = expected;
    inputExpected[index(Param::namOutput)] = raw[index(Param::namOutput)];
    auto outputExpected = expected;
    outputExpected[index(Param::namInput)] = raw[index(Param::namInput)];
    expect(render(inputOnly, enabled, Slot::amp) == render(fixture, inputExpected, Slot::amp)
           && render(outputOnly, enabled, Slot::amp) == render(fixture, outputExpected, Slot::amp),
           "One missing capture reference changed the other channel's calibration or manual trim");
}

void neuralCabinetBypass()
{
    using namespace cyfrin;
    if (!NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-cabinet-metadata-test.nam";
    const auto capture = [&path](std::string_view gearType)
    {
        writeNeuralFixture(path, gearType);
        auto model = NamModel::load(path, 48000);
        std::filesystem::remove(path);
        return model;
    };
    expect(capture("amp_cab")->includesCabinet() && capture("amp_pedal_cab")->includesCabinet()
           && capture("amp+cab")->includesCabinet() && capture("full_rig")->includesCabinet()
           && !capture("amp")->includesCabinet() && !capture("pedal_amp")->includesCabinet()
           && !capture("studio")->includesCabinet() && !capture({})->includesCabinet(),
           "The NAM capture was classified using the wrong cabinet metadata");

    const auto chainFor = [](std::initializer_list<Slot> audible, ParallelSection split = {})
    {
        RackChain chain { {}, {}, split };
        auto cursor = chain.order.begin();
        for (const auto slot : audible)
        {
            *cursor++ = slot;
            chain.included |= slotBit(slot);
        }
        for (const auto slot : defaultRackOrder)
            if (!chain.contains(slot))
                *cursor++ = slot;
        return chain;
    };
    const auto serial = chainFor({ Slot::amp, Slot::equalizer, Slot::cabinet });
    const auto reversed = chainFor({ Slot::cabinet, Slot::amp });
    const auto split = chainFor({ Slot::amp2, Slot::cabinet, Slot::amp, Slot::cabinet2 }, { 0, 2, 2 });
    const auto sharedBefore = chainFor({ Slot::amp, Slot::cabinet, Slot::cabinet2 }, { 1, 1, 1 });
    const auto sharedAfter = chainFor({ Slot::amp, Slot::amp2, Slot::cabinet }, { 0, 1, 1 });
    auto values = defaults();
    for (const auto enabled : effectSwitches)
        values[index(enabled)] = 0.0f;
    values[index(Param::input)] = values[index(Param::output)] = 0.0f;
    values[index(Param::ampOn)] = values[index(Param::cabOn)] = 1.0f;
    values[index(Param::branchBlend)] = 50.0f;
    auto dryCabinet = values;
    dryCabinet[index(Param::cabOn)] = 0.0f;
    Engine engine;
    const auto prepare = [&](std::string_view primary, std::string_view second, CabinetConvolution mode)
    {
        Engine::RigAssets assets;
        assets.models[0] = capture(primary);
        assets.models[1] = capture(second);
        engine.prepareRig(48000, std::move(assets), mode);
    };
    const auto render = [&engine](const RackChain& chain, const Values& controls, const Values& duplicates,
                                  float level = 0.25f)
    {
        std::array<float, 2048> left {}, right {};
        left[0] = level;
        engine.processRack(left.data(), right.data(), left.size(), controls, duplicates, RackPlayback { chain }, 120, false);
        expect(std::ranges::all_of(right, [](float sample) { return sample == 0.0f; }),
               "NAM cabinet handling leaked into the silent stereo channel");
        return left;
    };

    for (const auto mode : { CabinetConvolution::standard, CabinetConvolution::lowLatency })
    {
        prepare("amp_cab", "amp", mode);
        const auto automatic = render(serial, values, values);
        expect(engine.cabinetAutoBypassed(Slot::cabinet) && automatic[Engine::latencyFor(mode)] > 0.20f,
               "A combined capture kept the cabinet engaged or changed sample latency");
        prepare("amp_cab", "amp", mode);
        const auto bypassed = render(serial, dryCabinet, values);
        expect(automatic == bypassed, "Automatic bypass differed from a manually bypassed cabinet");

        engine.keepCabinetWithCapture(Slot::cabinet, true);
        prepare("amp_cab", "amp", mode);
        const auto forced = render(serial, values, values);
        expect(!engine.cabinetAutoBypassed(Slot::cabinet) && forced != automatic,
               "An explicit cabinet override did not restore convolution");
        engine.keepCabinetWithCapture(Slot::cabinet, false);
        prepare("amp", "amp", mode);
        expect(forced == render(serial, values, values) && !engine.cabinetAutoBypassed(Slot::cabinet),
               "A head-only capture did not follow the ordinary cabinet path");
    }

    prepare("amp_cab", "amp_pedal_cab", CabinetConvolution::standard);
    render(reversed, values, values);
    expect(!engine.cabinetAutoBypassed(Slot::cabinet), "A cabinet before the NAM capture was bypassed");
    render(sharedBefore, values, values, 0.0f);
    expect(engine.cabinetAutoBypassed(Slot::cabinet) && engine.cabinetAutoBypassed(Slot::cabinet2),
           "The common upstream capture did not reach both branches after a routing edit");
    render(sharedAfter, values, values, 0.0f);
    expect(engine.cabinetAutoBypassed(Slot::cabinet), "A shared cabinet double-filtered two combined branches");
    engine.publishModel(capture("amp"), Slot::amp);
    render(sharedAfter, values, values, 0.0f);
    expect(!engine.cabinetAutoBypassed(Slot::cabinet),
           "A shared cabinet stayed bypassed after one branch changed to a head-only model");
    render(split, values, values, 0.0f);
    expect(engine.cabinetAutoBypassed(Slot::cabinet) && !engine.cabinetAutoBypassed(Slot::cabinet2),
           "A NAM capture bypassed the wrong split cabinet or assumed amp and cabinet slot numbers match");
    auto ampOff = values;
    ampOff[index(Param::ampOn)] = 0.0f;
    render(split, values, ampOff, 0.0f);
    expect(!engine.cabinetAutoBypassed(Slot::cabinet), "A manually bypassed NAM amp still bypassed its cabinet");

    prepare("amp", "amp_pedal_cab", CabinetConvolution::standard);
    const auto splitAutomatic = render(split, values, values);
    prepare("amp", "amp_pedal_cab", CabinetConvolution::standard);
    const auto splitManual = render(split, dryCabinet, values);
    expect(splitAutomatic == splitManual && !engine.cabinetAutoBypassed(Slot::cabinet2),
           "The split did not preserve the head-only branch while bypassing the other branch's cabinet");
}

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

void cabinetMicrophonePositions()
{
    using namespace cyfrin;
    constexpr std::array moves {
        std::pair { CabinetMicrophone::coilD1, CabinetMicrophone::coilD1OnAxis },
        std::pair { CabinetMicrophone::coilD1At25cm, CabinetMicrophone::coilD1EdgeAt25cm },
        std::pair { CabinetMicrophone::weftR1, CabinetMicrophone::weftR1OnAxis },
        std::pair { CabinetMicrophone::folioC1, CabinetMicrophone::folioC1OnAxis },
        std::pair { CabinetMicrophone::room41, CabinetMicrophone::room41Centered }
    };
    for (const auto rate : { 8000.0, 44100.0, 96000.0, 192000.0 })
        for (const auto& cabinet : cabinetModels)
        {
            const auto factory = cabinetImpulse(rate, cabinet.model);
            for (const auto [from, to] : moves)
            {
                expect(supportsCabinetMicrophone(cabinet.model, from) && supportsCabinetMicrophone(cabinet.model, to),
                       "A factory cabinet was missing a draggable microphone position");
                const auto original = cabinetImpulse(rate, cabinet.model, from);
                const auto moved = cabinetImpulse(rate, cabinet.model, to);
                expect(!original.empty() && original.size() == moved.size(),
                       "Moving a cabinet mic changed the response length");
                for (const auto* impulse : { &original, &moved })
                    expect(impulse->front() > 0.0f && *impulse != factory
                           && std::ranges::all_of(*impulse, [](float sample) { return std::isfinite(sample); }),
                           "A moved cabinet mic was silent, unaligned, unstable, or still used the factory response");
                float difference = 0.0f;
                for (std::size_t i = 0; i < original.size(); ++i)
                    difference += std::abs(original[i] - moved[i]);
                expect(difference > 0.001f, "Dragging a cabinet mic did not change its modeled sound");
            }
        }
}

void cabinetMicrophoneBlend()
{
    using namespace cyfrin;
    constexpr CabinetVoicing pair { CabinetModel::crossbeam, CabinetMicrophone::coilD1At25cm, CabinetMicrophone::room41 };
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
    {
        auto a = Engine::prepareCabinet(rate, {}, { pair.model, pair.microphone });
        auto b = Engine::prepareCabinet(rate, {}, { pair.model, *pair.blendMicrophone });
        auto onlyA = Engine::prepareCabinet(rate, {}, pair);
        auto onlyB = Engine::prepareCabinet(rate, {}, pair);
        auto mixed = Engine::prepareCabinet(rate, {}, pair);
        auto automated = Engine::prepareCabinet(rate, {}, pair);
        auto inverted = Engine::prepareCabinet(rate, {}, pair);
        auto onlyBInverted = Engine::prepareCabinet(rate, {}, pair);
        auto singleMicInverted = Engine::prepareCabinet(rate, {}, { pair.model, pair.microphone });
        auto settings = defaults();
        for (auto* cabinet : { a.get(), b.get(), mixed.get() })
            cabinet->configure(settings, true);
        settings[index(Param::cabMicBlend)] = 0.0f;
        automated->configure(settings, true);
        settings[index(Param::cabMicBlend)] = 100.0f;
        onlyB->configure(settings, true);
        settings[index(Param::cabMicInvert)] = 1.0f;
        onlyBInverted->configure(settings, true);
        singleMicInverted->configure(settings, true);
        settings[index(Param::cabMicBlend)] = 50.0f;
        inverted->configure(settings, true);
        settings[index(Param::cabMicBlend)] = 0.0f;
        onlyA->configure(settings, true);
        settings[index(Param::cabMicInvert)] = 0.0f;
        settings[index(Param::cabMicBlend)] = 100.0f;

        double difference = 0.0;
        double automatedRoom = 0.0;
        const auto switchFrame = static_cast<std::size_t>(0.004 * rate);
        const auto duration = static_cast<std::size_t>(0.060 * rate);
        for (std::size_t i = 0; i < duration; ++i)
        {
            if (i == switchFrame)
                automated->configure(settings, false);
            const Stereo input { i == 0 ? 0.50f : 0.0f, 0.0f };
            const auto first = a->process(input);
            const auto second = b->process(input);
            const auto middle = mixed->process(input);
            const auto moving = automated->process(input);
            const auto opposite = inverted->process(input);
            const auto invertedSecond = onlyBInverted->process(input);
            expect(onlyA->process(input) == first && onlyB->process(input) == second,
                   "A blend endpoint changed the selected microphone or its latency");
            expect(std::abs(middle[0] - 0.5f * (first[0] + second[0])) < 2.0e-6f && middle[1] == 0.0f && moving[1] == 0.0f,
                   "Mic blend was nonlinear or leaked audio between stereo channels");
            expect(invertedSecond[0] == -second[0] && invertedSecond[1] == 0.0f
                   && std::abs(opposite[0] - 0.5f * (first[0] - second[0])) < 2.0e-6f && opposite[1] == 0.0f,
                   "Polarity inversion changed the first mic or leaked audio between channels");
            expect(singleMicInverted->process(input) == first, "Mic inversion affected a cabinet with one impulse");
            difference += std::abs(first[0] - second[0]);
            if (i < switchFrame)
                expect(moving == first, "The second microphone leaked at zero blend");
            else
            {
                const auto elapsed = static_cast<double>(i + 1 - switchFrame) / rate;
                const auto target = std::lerp(first[0], second[0], static_cast<float>(-std::expm1(-elapsed / 0.015)));
                expect(std::abs(moving[0] - target) < 2.0e-4f,
                       "Mic blend automation switched abruptly or lost its convolution history");
                automatedRoom += std::abs(moving[0] - first[0]);
            }
        }
        expect(difference > 0.2 && automatedRoom > 0.015,
               "The two microphone paths or their automated blend were indistinguishable");
    }

    auto values = defaults();
    for (const auto step : effectSwitches)
        values[index(step)] = 0;
    values[index(Param::cabOn)] = 1;
    values[index(Param::cabMicBlend)] = 35.0f;
    values[index(Param::cabMicDelay)] = 2.25f;
    Engine engine;
    engine.prepare(48000);
    engine.publishCabinet(Engine::prepareCabinet(48000, {}, pair));
    std::array<float, 4096> swapped {}, reference {};
    engine.process(swapped.data(), nullptr, swapped.size(), values);
    swapped.front() = reference.front() = 0.50f;
    engine.process(swapped.data(), nullptr, swapped.size(), values);

    Engine clean;
    Engine::RigAssets assets;
    assets.cabinets.front() = Engine::prepareCabinet(48000, {}, pair);
    clean.prepareRig(48000, std::move(assets));
    clean.process(reference.data(), nullptr, reference.size(), values);
    expect(swapped == reference && swapped[Engine::latency] > 0.0f,
           "Switching to a cabinet microphone pair changed its impulse or added latency");
}

void cabinetPolarityTransition()
{
    using namespace cyfrin;
    constexpr double rate = 48000.0;
    constexpr std::size_t invertAt = 2000;
    constexpr std::size_t restoreAt = 4000;
    constexpr std::array firstImpulse { 0.25f };
    constexpr std::array secondImpulse { 0.75f };
    constexpr std::array unitImpulse { 1.0f };
    Cabinet switched, reference;
    switched.prepare(rate, firstImpulse, secondImpulse);
    reference.prepare(rate, unitImpulse);
    auto settings = defaults();
    switched.configure(settings, true);
    reference.configure(settings, true);
    const auto polarityAt = [](std::size_t frame)
    {
        constexpr auto smoothingFrames = 0.005 * rate;
        if (frame < invertAt)
            return 1.0;
        if (frame < restoreAt)
            return -1.0 + 2.0 * std::exp(-static_cast<double>(frame - invertAt + 1) / smoothingFrames);
        const auto atRestore = -1.0 + 2.0 * std::exp(-static_cast<double>(restoreAt - invertAt) / smoothingFrames);
        return 1.0 + (atRestore - 1.0) * std::exp(-static_cast<double>(frame - restoreAt + 1) / smoothingFrames);
    };
    for (std::size_t i = 0; i < 6500; ++i)
    {
        if (i == invertAt || i == restoreAt)
        {
            settings[index(Param::cabMicInvert)] = i == invertAt ? 1.0f : 0.0f;
            switched.configure(settings, false);
        }
        const Stereo input { 0.3f * std::sin(0.083f * static_cast<float>(i)), 0.0f };
        // With a single tap per mic, its contribution is known at the output
        // frame. Feed that expected mix through a latency-matched reference.
        const auto sign = static_cast<float>(polarityAt(i + Convolver::partitionSize));
        const auto gain = 0.5f * (firstImpulse.front() + secondImpulse.front() * sign);
        const auto expected = reference.process({ input[0] * gain, 0.0f });
        const auto actual = switched.process(input);
        expect(std::abs(actual[0] - expected[0]) < 2.0e-6f && actual[1] == 0.0f,
               "Live polarity switching changed the first mic level or stepped the second mic gain");
    }
}

void cabinetMicAlignment()
{
    using namespace cyfrin;
    constexpr std::array firstImpulse { 1.0f };
    constexpr std::array secondImpulse { 0.5f };
    constexpr std::array linearTap { 0.5f, 0.5f };
    constexpr std::array cubicTap { -0.0625f, 0.5625f, 0.5625f, -0.0625f };
    constexpr std::array integerTap { 1.0f };
    for (const auto rate : { 8000.0, 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto verify = [rate, &firstImpulse, &secondImpulse](float samples, std::size_t tapStart,
                                                                 std::span<const float> taps, bool invert)
        {
            auto settings = defaults();
            settings[index(Param::cabMicDelay)] = samples * static_cast<float>(1000.0 / rate);
            settings[index(Param::cabMicInvert)] = invert ? 1.0f : 0.0f;
            const auto secondGain = invert ? -0.25f : 0.25f;
            const auto firstDelayed = samples < 0.0f;
            std::vector<float> blendedImpulse(tapStart + taps.size());
            blendedImpulse.front() = firstDelayed ? secondGain : 0.50f;
            for (std::size_t i = 0; i < taps.size(); ++i)
                blendedImpulse[tapStart + i] += taps[i] * (firstDelayed ? 0.50f : secondGain);

            Cabinet aligned, reference;
            aligned.prepare(rate, firstImpulse, secondImpulse);
            reference.prepare(rate, blendedImpulse);
            aligned.configure(settings, true);
            reference.configure(settings, true);
            for (std::size_t i = 0; i < tapStart + 512; ++i)
            {
                const Stereo input { i == 0 ? 0.5f : 0.0f, 0.0f };
                const auto actual = aligned.process(input);
                const auto expected = reference.process(input);
                expect(std::abs(actual[0] - expected[0]) < 2.0e-5f && actual[1] == 0.0f,
                       "The mic alignment selected the wrong path, used the wrong delay, or leaked stereo history");
            }
        };
        verify(0.5f, 0, linearTap, false);
        verify(-0.5f, 0, linearTap, true);
        verify(2.5f, 1, cubicTap, true);
        verify(-2.5f, 1, cubicTap, false);
        const auto maximumFrames = static_cast<std::size_t>(rate * 0.005);
        verify(static_cast<float>(maximumFrames), maximumFrames, integerTap, false);
        verify(-static_cast<float>(maximumFrames), maximumFrames, integerTap, false);
    }

    constexpr double rate = 48000.0;
    constexpr int fadeFrames = 480;
    constexpr int firstChange = 1000;
    constexpr int queuedChange = firstChange + 100;
    constexpr int nextChange = firstChange + fadeFrames;
    constexpr int secondDelay = 48;
    constexpr int firstDelay = 96;
    Cabinet switched, reference;
    switched.prepare(rate, firstImpulse, secondImpulse);
    reference.prepare(rate, firstImpulse);
    auto settings = defaults();
    switched.configure(settings, true);
    reference.configure(settings, true);
    const auto source = [](int frame)
    {
        return frame >= 0 ? 0.20f * std::sin(0.047f * static_cast<float>(frame)) : 0.0f;
    };
    for (int i = 0; i < 3000; ++i)
    {
        if (i == firstChange || i == queuedChange)
        {
            settings[index(Param::cabMicDelay)] = i == firstChange ? 1.0f : -2.0f;
            switched.configure(settings, false);
        }
        const auto frame = i + static_cast<int>(Convolver::partitionSize);
        const auto fade = [frame](int start)
        {
            return std::clamp(static_cast<float>(frame - start) / fadeFrames, 0.0f, 1.0f);
        };
        const auto aligned = 0.75f * source(i);
        const auto laterSecond = 0.50f * source(i) + 0.25f * source(i - secondDelay);
        const auto laterFirst = 0.50f * source(i - firstDelay) + 0.25f * source(i);
        const auto expectedInput = frame < nextChange
            ? std::lerp(aligned, laterSecond, fade(firstChange)) : std::lerp(laterSecond, laterFirst, fade(nextChange));
        const auto expected = reference.process({ expectedInput, 0.0f });
        const auto actual = switched.process({ source(i), 0.0f });
        expect(std::abs(actual[0] - expected[0]) < 3.0e-5f && actual[1] == 0.0f,
               "Automating the mic delay did not crossfade between aligned paths and apply the latest setting");
    }
}

void cabinetOutputLevel()
{
    using namespace cyfrin;
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
        for (const auto second : { std::optional<CabinetMicrophone>{}, std::optional{CabinetMicrophone::room41} })
        {
            const CabinetVoicing voicing { CabinetModel::crossbeam, CabinetMicrophone::coilD1At25cm, second };
            auto reference = Engine::prepareCabinet(rate, {}, voicing);
            auto changed = Engine::prepareCabinet(rate, {}, voicing);
            auto settings = defaults();
            settings[index(Param::cabMicBlend)] = 42.0f;
            settings[index(Param::cabMicDelay)] = 1.375f;
            settings[index(Param::cabMicInvert)] = 1.0f;
            reference->configure(settings, true);
            changed->configure(settings, true);

            const auto reduceAt = static_cast<std::size_t>(0.02 * rate);
            const auto boostAt = static_cast<std::size_t>(0.05 * rate);
            const auto end = static_cast<std::size_t>(0.12 * rate);
            const auto reduced = dbToGain(-24.0f);
            const auto boosted = dbToGain(12.0f);
            const auto smooth = [rate](float from, float to, std::size_t frames)
            {
                return to + (from - to) * static_cast<float>(std::exp(-static_cast<double>(frames) / (0.010 * rate)));
            };
            const auto beforeBoost = smooth(1.0f, reduced, boostAt - reduceAt);
            for (std::size_t i = 0; i < end; ++i)
            {
                if (i == reduceAt || i == boostAt)
                {
                    settings[index(Param::cabLevel)] = i == reduceAt ? -24.0f : 12.0f;
                    changed->configure(settings, false);
                }
                const auto gain = i < reduceAt ? 1.0f : i < boostAt
                    ? smooth(1.0f, reduced, i - reduceAt + 1) : smooth(beforeBoost, boosted, i - boostAt + 1);
                const auto frame = static_cast<float>(i);
                const Stereo input { 0.23f * std::sin(0.043f * frame), 0.17f * std::cos(0.061f * frame) };
                const auto expected = reference->process(input);
                const auto actual = changed->process(input);
                for (std::size_t channel = 0; channel < input.size(); ++channel)
                    expect(std::abs(actual[channel] - expected[channel] * gain) < 5.0e-6f,
                           "Cabinet level changed the filter response, mixed the stereo channels, or stepped during automation");
            }
        }

    Engine bypassed;
    bypassed.prepare(48000);
    auto values = defaults();
    for (const auto enabled : effectSwitches)
        values[index(enabled)] = 0.0f;
    values[index(Param::output)] = 0.0f;
    values[index(Param::cabLevel)] = 12.0f;
    std::array<float, 1024> dry {}, dryRight {};
    dry.front() = 0.20f;
    dryRight.front() = 0.10f;
    values[index(Param::cabPan)] = 100.0f;
    bypassed.process(dry.data(), dryRight.data(), dry.size(), values);
    expect(dry[Engine::latency] == 0.20f && dryRight[Engine::latency] == 0.10f,
           "Cabinet level or pan affected its aligned dry bypass");
}

void cabinetStereoPan()
{
    using namespace cyfrin;
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
    {
        constexpr CabinetVoicing voicing {
            CabinetModel::crossbeam, CabinetMicrophone::coilD1At25cm, CabinetMicrophone::room41
        };
        auto centered = Engine::prepareCabinet(rate, {}, voicing);
        auto left = Engine::prepareCabinet(rate, {}, voicing);
        auto right = Engine::prepareCabinet(rate, {}, voicing);
        auto automated = Engine::prepareCabinet(rate, {}, voicing);
        auto settings = defaults();
        settings[index(Param::cabLevel)] = -3.0f;
        settings[index(Param::cabMicBlend)] = 37.0f;
        settings[index(Param::cabMicDelay)] = 1.375f;
        centered->configure(settings, true);
        automated->configure(settings, true);
        settings[index(Param::cabPan)] = -100.0f;
        left->configure(settings, true);
        settings[index(Param::cabPan)] = 100.0f;
        right->configure(settings, true);

        const auto leftAt = static_cast<std::size_t>(0.02 * rate);
        const auto rightAt = static_cast<std::size_t>(0.05 * rate);
        const auto duration = static_cast<std::size_t>(0.14 * rate);
        const auto smooth = [rate](float from, float to, std::size_t frames)
        {
            return to + (from - to) * static_cast<float>(std::exp(-static_cast<double>(frames) / (0.010 * rate)));
        };
        const auto beforeRight = smooth(0.0f, -1.0f, rightAt - leftAt);
        for (std::size_t i = 0; i < duration; ++i)
        {
            if (i == leftAt || i == rightAt)
            {
                settings[index(Param::cabPan)] = i == leftAt ? -100.0f : 100.0f;
                automated->configure(settings, false);
            }
            // The input uses both channels independently, then leaves one silent.
            const auto frame = static_cast<float>(i);
            const Stereo input { 0.23f * std::sin(0.043f * frame), i < rightAt ? 0.17f * std::cos(0.061f * frame) : 0.0f };
            const auto center = centered->process(input);
            const auto wideLeft = left->process(input);
            const auto wideRight = right->process(input);
            const auto moving = automated->process(input);
            const auto mono = 0.5f * (center[0] + center[1]);
            expect(wideLeft == Stereo{ mono, 0.0f } && wideRight == Stereo{ 0.0f, mono },
                   "Hard-panned cabinets did not route both input channels to the selected side");

            const auto position = i < leftAt ? 0.0f : i < rightAt
                ? smooth(0.0f, -1.0f, i - leftAt + 1) : smooth(beforeRight, 1.0f, i - rightAt + 1);
            const auto leftward = std::max(0.0f, -position);
            const auto rightward = std::max(0.0f, position);
            const auto expectedLeft = (1.0f - rightward - 0.5f * leftward) * center[0] + 0.5f * leftward * center[1];
            const auto expectedRight = (1.0f - leftward - 0.5f * rightward) * center[1] + 0.5f * rightward * center[0];
            expect(std::abs(moving[0] - expectedLeft) < 3.0e-6f && std::abs(moving[1] - expectedRight) < 3.0e-6f,
                   "Cabinet pan automation stepped or changed a channel outside its expected pan law");
        }
    }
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

void serialRoutingHistory()
{
    using cyfrin::Effect;
    using cyfrin::Slot;
    const auto withFront = [](std::array<Effect, 7> front)
    {
        auto order = cyfrin::serialOrder;
        std::ranges::copy(front, order.begin());
        return order;
    };
    const auto original = withFront({ Effect::gate, Effect::drive, Effect::compressor, Effect::amp,
                                     Effect::delay, Effect::cabinet, Effect::equalizer });
    const auto moved = withFront({ Effect::gate, Effect::amp, Effect::compressor, Effect::cabinet,
                                  Effect::delay, Effect::drive, Effect::equalizer });
    cyfrin::SignalRouting routing;
    routing.restore({ original, cyfrin::studioEffects });
    expect(!routing.move(Slot::drive, Slot::drive)
           && !routing.move(Slot::drive, Slot::delay), "Invalid moves entered routing history");
    expect(routing.move(Slot::drive, Slot::cabinet) && routing.audioChain().order == cyfrin::rackOrder(moved),
           "Chain move changed a hidden slot or moved the wrong stages");
    expect(routing.undo() && routing.audioChain().order == cyfrin::rackOrder(original) && routing.state().canRedo, "Chain undo failed");
    expect(routing.redo() && routing.audioChain().order == cyfrin::rackOrder(moved) && !routing.state().canRedo, "Chain redo failed");
    expect(routing.undo() && routing.move(Slot::amp, Slot::drive)
           && !routing.redo(), "A new move failed to discard the redo branch");

    routing.restore({ original, cyfrin::studioEffects });
    expect(!routing.state().canUndo && !routing.state().canRedo, "Restoring a session kept old routing edits");
    for (int i = 0; i < 65; ++i)
        expect(routing.move(Slot::drive, Slot::amp), "Repeated chain moves stopped working");
    int undoCount = 0;
    while (undoCount < 65 && routing.undo())
        ++undoCount;
    expect(undoCount == 32, "Routing history did not retain its bounded undo window");
    expect(cyfrin::SignalRouting::decodeLegacyOrder(0xfac688u) == cyfrin::serialOrder,
           "The original preset order did not migrate with the chorus slot appended");
}

void serialRoutingMembership()
{
    using cyfrin::Slot;
    using Placement = cyfrin::SignalRouting::Placement;
    const auto visible = [](const cyfrin::RackChain& chain)
    {
        std::vector<Slot> effects;
        std::copy_if(chain.order.begin(), chain.order.end(), std::back_inserter(effects),
                     [&chain](Slot effect) { return chain.contains(effect); });
        return effects;
    };
    cyfrin::SignalRouting routing;
    const auto original = routing.audioChain();
    expect(!routing.insert(Slot::amp) && !routing.insert(Slot::gate, Slot::delay)
           && !routing.remove(Slot::reverb) && !routing.replace(Slot::amp, Slot::cabinet)
           && !routing.state().canUndo, "An unavailable module edit entered history");
    expect(routing.insert(Slot::gate, Slot::amp, Placement::before)
           && visible(routing.audioChain()) == std::vector { Slot::drive, Slot::gate, Slot::amp, Slot::cabinet },
           "Insertion did not respect the anchor position");
    expect(routing.insert(Slot::reverb)
           && visible(routing.audioChain()).back() == Slot::reverb, "Append did not insert at the end");
    const auto inserted = routing.audioChain();
    expect(routing.replace(Slot::gate, Slot::delay)
           && visible(routing.audioChain()) == std::vector { Slot::drive, Slot::delay, Slot::amp,
                                                        Slot::cabinet, Slot::reverb },
           "Replacement did not preserve the source slot");
    expect(routing.remove(Slot::amp) && !routing.audioChain().contains(Slot::amp), "Removal did not update membership");

    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::ampGain)] = 73.0f;
    values[cyfrin::index(cyfrin::Param::delayOn)] = 1.0f;
    const auto rendered = routing.audioChain().renderValues(values);
    expect(rendered[cyfrin::index(cyfrin::Param::ampOn)] == 0.0f
           && rendered[cyfrin::index(cyfrin::Param::delayOn)] == 1.0f
           && rendered[cyfrin::index(cyfrin::Param::ampGain)] == 73.0f,
           "An absent module was enabled or its saved settings were altered");
    expect(routing.undo() && routing.undo() && routing.audioChain() == inserted && routing.redo()
           && routing.audioChain().contains(Slot::delay), "Module edits did not undo and redo in order");
    routing.restore({ cyfrin::serialOrder, 0 });
    expect(visible(routing.audioChain()).empty() && !routing.state().canUndo, "Empty chain did not restore");

    cyfrin::Engine engine;
    engine.prepare(48000);
    auto emptySettings = routing.audioChain().renderValues(values);
    emptySettings[cyfrin::index(cyfrin::Param::output)] = 0.0f;
    std::array<float, 512> impulse {};
    impulse.front() = 0.25f;
    engine.processRack(impulse.data(), nullptr, impulse.size(), emptySettings, {}, routing.audioChain().order, 120, false);
    std::array<float, 512> aligned {};
    aligned[cyfrin::Engine::latency] = 0.25f;
    expect(impulse == aligned, "Removing every module changed the reported dry-path latency");

    expect(routing.insert(Slot::amp) && visible(routing.audioChain()) == std::vector { Slot::amp },
           "Insertion into an empty chain failed");
    routing.restore(original);
    expect(routing.audioChain() == original, "Factory membership did not restore");
}

void serialRoutingAudio()
{
    constexpr std::size_t switchFrame = 4096;
    std::array<float, 8192> baseline {};
    for (std::size_t i = 0; i < baseline.size(); ++i)
        baseline[i] = static_cast<float>(0.13 * std::sin(2 * std::numbers::pi * 147.0 * i / 48000.0));
    auto edited = baseline;
    const auto values = cyfrin::studioPresets().front().values;
    auto revisedOrder = cyfrin::serialOrder;
    std::swap(revisedOrder[2], revisedOrder[3]);
    cyfrin::Engine unchangedRig, editedRig;
    unchangedRig.prepare(48000);
    editedRig.prepare(48000);
    unchangedRig.process(baseline.data(), nullptr, baseline.size(), values);
    editedRig.process(edited.data(), nullptr, switchFrame, values);
    for (auto offset = switchFrame; offset < edited.size(); offset += 37)
        editedRig.process(edited.data() + offset, nullptr, std::min<std::size_t>(37, edited.size() - offset),
                          values, revisedOrder);

    expect(std::abs(baseline[switchFrame] - edited[switchFrame]) < 1.0e-6f,
           "Changing routing immediately replaced the previous signal");
    float difference = 0.0f;
    for (auto offset = switchFrame; offset < edited.size(); ++offset)
    {
        expect(std::isfinite(edited[offset]) && std::abs(edited[offset]) < 0.98f,
               "Reordering the active rig produced invalid output");
        if (offset > switchFrame + 1024)
            difference += std::abs(edited[offset] - baseline[offset]);
    }
    expect(difference > 1.0f, "Reordering the active amp and pedal did not change the rendered audio");
}

void expanderDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::expanderThreshold)] = -30;
    values[index(Param::expanderRatio)] = 2;
    values[index(Param::expanderRange)] = 15;
    values[index(Param::expanderRelease)] = 60;
    Expander pedal;
    for (const auto rate : { 22050u, 48000u, 96000u, 192000u })
    {
        pedal.prepare(rate);
        pedal.configure(values, true);
        const auto hold = [&](float decibels)
        {
            const Stereo input { dbToGain(decibels), -0.25f * dbToGain(decibels) };
            Stereo output {};
            for (unsigned i = 0; i < rate; ++i)
                output = pedal.process(input);
            expect(output[1] == -0.25f * output[0], "The expander changed stereo balance");
            return 20.0f * std::log10(output[0] / input[0]);
        };
        expect(std::abs(hold(-18)) < 0.02f, "The expander attenuated a note above threshold");
        expect(std::abs(hold(-30) + 0.75f) < 0.03f, "The expander midpoint did not follow the soft knee");
        expect(std::abs(hold(-36) + 6.0f) < 0.04f, "The expander did not apply the selected ratio below threshold");
        expect(std::abs(hold(-68) + 15.0f) < 0.04f, "The expander did not respect its attenuation range");
        auto unity = values;
        unity[index(Param::expanderRatio)] = 1;
        pedal.configure(unity, false);
        expect(std::abs(hold(-68)) < 0.02f, "The expander 1:1 setting was not unity gain");
        unity = values;
        unity[index(Param::expanderRange)] = 0;
        pedal.configure(unity, false);
        expect(std::abs(hold(-68)) < 0.02f, "Zero range did not disable attenuation");
    }

    constexpr auto rate = 48000u;
    const auto timing = [&](float attackMs, float releaseMs)
    {
        values[index(Param::expanderAttack)] = attackMs;
        values[index(Param::expanderRelease)] = releaseMs;
        pedal.prepare(rate);
        pedal.configure(values, true);
        for (unsigned i = 0; i < 4 * rate; ++i)
            pedal.process({ 0.0001f, 0.0f });
        for (unsigned i = 0; i < rate / 200; ++i)
            pedal.process({ 0.25f, 0.01f });
        const auto onset = pedal.gainReduction();
        for (unsigned i = 0; i < rate / 2; ++i)
            pedal.process({ 0.25f, 0.01f });
        for (unsigned i = 0; i < rate / 10; ++i)
            pedal.process({ 0.0001f, 0.0f });
        return std::array { onset, pedal.gainReduction() };
    };
    const auto fast = timing(0.5f, 25.0f);
    const auto slow = timing(25.0f, 600.0f);
    expect(fast[0] < 0.1f && slow[0] > 8.0f, "Attack did not control how quickly a picked note opens the expander");
    expect(fast[1] > 12.0f && slow[1] < 3.0f, "Release did not control the attenuation trajectory after a note");

    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(Slot::expander) | slotBit(Slot::expander2) });
    auto engine = std::make_unique<Engine>();
    engine->prepare(rate);
    values[index(Param::output)] = values[index(Param::protection)] = 0;
    values[index(Param::expanderOn)] = 1;
    values[index(Param::expanderRelease)] = 25;
    values[index(Param::expanderRange)] = 6;
    auto duplicates = values;
    duplicates[index(Param::expanderRange)] = 14;
    std::array<float, 512> left, right;
    for (int i = 0; i < 40; ++i)
    {
        left.fill(0.001f);
        right.fill(-0.0005f);
        engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, false);
    }
    expect(std::abs(engine->dynamicsMeterDb(Slot::expander) - 6) < 0.04f
           && std::abs(engine->dynamicsMeterDb(Slot::expander2) - 14) < 0.04f,
           "Expander instances did not publish independent gain reduction");
    engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, true);
    expect(engine->dynamicsMeterDb(Slot::expander) == 0 && engine->dynamicsMeterDb(Slot::expander2) == 0,
           "Rig bypass did not clear the expander meters");
}

void limiterDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::limiterCeiling)] = -9.0f;
    for (const auto rate : { 44100, 48000, 96000 })
    {
        Limiter pedal;
        pedal.prepare(rate);
        pedal.configure(values, true);
        constexpr Stereo quiet { -0.125f, 0.0625f };
        expect(pedal.process(quiet) == quiet && pedal.gainReduction() == 0,
               "The limiter changed audio below its ceiling before an overload");
        const auto ceiling = dbToGain(-9.0f);
        const Stereo peaks { -1.0f, 2.0f };
        const auto firstPeak = pedal.process(peaks);
        expect(std::abs(firstPeak[1] - ceiling) < 1.0e-6f && firstPeak[0] == -0.5f * firstPeak[1],
               "The limiter missed the first transient or changed stereo balance");
        const auto oppositePeak = pedal.process({ -3.0f, 1.5f });
        expect(std::abs(oppositePeak[0] + ceiling) < 1.0e-6f && oppositePeak[1] == -0.5f * oppositePeak[0],
               "The limiter did not follow the larger peak in the other channel");

        const auto recovery = [&](float milliseconds)
        {
            auto driven = values;
            driven[index(Param::limiterDrive)] = 6.0f;
            driven[index(Param::limiterRelease)] = milliseconds;
            pedal.prepare(rate);
            pedal.configure(driven, true);
            const auto output = pedal.process(quiet);
            expect(std::abs(output[0] - quiet[0] * dbToGain(6.0f)) < 1.0e-6f,
                   "The limiter drive did not amplify below the ceiling");
            const auto transient = pedal.process({ 1.0f, -0.5f });
            expect(std::abs(transient[0] - ceiling) < 1.0e-6f
                   && std::abs(pedal.gainReduction() - 15.0f) < 1.0e-5f,
                   "The driven limiter did not hold its ceiling or report gain reduction");
            for (int i = 0; i < rate / 20; ++i)
                pedal.process({ 0.0f, 0.0f });
            return pedal.gainReduction();
        };
        expect(recovery(10.0f) < 0.1f && recovery(500.0f) > 10.0f,
               "The limiter release time did not control gain recovery after a peak");
    }

    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(Slot::limiter) | slotBit(Slot::limiter2) });
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    values[index(Param::output)] = values[index(Param::protection)] = 0;
    values[index(Param::limiterOn)] = 1;
    auto duplicates = values;
    duplicates[index(Param::limiterCeiling)] = -15.0f;
    std::array<float, 512> left, right;
    for (int i = 0; i < 24; ++i)
    {
        left.fill(0.5f);
        right.fill(-0.25f);
        engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, false);
    }
    expect(std::abs(engine->dynamicsMeterDb(Slot::limiter) - (9.0f + 20.0f * std::log10(0.5f))) < 0.01f
           && std::abs(engine->dynamicsMeterDb(Slot::limiter2) - 6.0f) < 0.01f
           && std::abs(left.back() - dbToGain(-15.0f)) < 1.0e-5f
           && std::abs(right.back() + 0.5f * left.back()) < 1.0e-5f,
           "Limiter instances did not apply their independent settings or report their own gain reduction");
    engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, true);
    expect(engine->dynamicsMeterDb(Slot::limiter) == 0 && engine->dynamicsMeterDb(Slot::limiter2) == 0,
           "Rig bypass did not clear the limiter meters");
}

void noiseSuppressorDsp()
{
    using namespace cyfrin;
    NoiseSuppressor pedal;
    auto values = defaults();
    constexpr auto rate = 48000u;
    const auto toneGain = [&](float frequency, float amplitude)
    {
        pedal.prepare(rate);
        pedal.configure(values, true);
        double inputEnergy = 0, outputEnergy = 0;
        for (unsigned i = 0; i < 2 * rate; ++i)
        {
            const auto input = amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * frequency * i / rate));
            const auto output = pedal.process({ input, -0.5f * input });
            expect(std::abs(output[0] * -0.5f - output[1]) < 1.0e-6f, "Stillwire changed stereo balance");
            if (i >= rate)
            {
                inputEnergy += input * input;
                outputEnergy += output[0] * output[0];
            }
        }
        return 10.0 * std::log10(outputEnergy / inputEnergy);
    };
    values[index(Param::suppressHiss)] = 0;
    for (const auto mode : { 1, 2 })
    {
        values[index(Param::suppressHum)] = static_cast<float>(mode);
        const auto mains = mode == 1 ? 50.0f : 60.0f;
        for (const auto harmonic : { 1.0f, 2.0f, 3.0f })
            expect(toneGain(harmonic * mains, 0.1f) < -30.0, "The selected hum bank did not notch a mains harmonic");
        const auto other = mode == 1 ? 60.0f : 50.0f;
        expect(std::abs(toneGain(other, 0.1f)) < 0.35 && std::abs(toneGain(220, 0.1f)) < 0.1,
               "A narrow mains notch removed the deselected fundamental or a guitar note");
    }
    values[index(Param::suppressHum)] = 0;
    values[index(Param::suppressHiss)] = 15;
    expect(toneGain(10000, 0.0001f) < -10.0 && pedal.hissReduction() > 14.0f,
           "Stillwire did not reduce quiet hiss by the selected shelf depth");
    expect(std::abs(toneGain(10000, 0.2f)) < 0.2 && pedal.hissReduction() < 0.1f,
           "Stillwire's shelf did not open for strong attacks");
    expect(std::abs(toneGain(220, 0.0001f)) < 0.2, "The hiss shelf muted a quiet guitar fundamental");
}

void volumePedalDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    VolumePedal pedal;
    constexpr Stereo input { 0.4f, -0.65f };
    for (const auto rate : { 44100u, 96000u })
    {
        pedal.prepare(rate);
        expect(pedal.process(input) == input, "A new volume pedal did not pass stereo at unity");
        values[index(Param::volumePosition)] = 50;
        pedal.configure(values, true);
        expect(pedal.process(input) == Stereo { input[0] * 0.125f, input[1] * 0.125f },
               "Volume pedal halfway gain or stereo tracking was incorrect");
        values[index(Param::volumePosition)] = 0;
        pedal.configure(values, false);
        const auto first = pedal.process(input);
        expect(first[0] > 0.04f && first[0] < input[0] * 0.125f, "Volume pedal did not smooth a sudden heel movement");
        for (unsigned frame = 0; frame < rate / 5; ++frame)
            pedal.process(input);
        expect(pedal.process(input) == Stereo {}, "Volume pedal heel did not settle to exact mute");
        values[index(Param::volumePosition)] = 100;
        pedal.configure(values, false);
        expect(pedal.process(input)[0] < 0.01f, "Volume pedal jumped directly from mute to unity");
        for (unsigned frame = 0; frame < rate / 5; ++frame)
            pedal.process(input);
        expect(pedal.process(input) == input, "Volume pedal toe did not settle back to unity");
    }

    SignalRouting routing;
    routing.restore({ defaultRackOrder, {} });
    expect(routing.insert(Slot::volumePedal) && routing.insert(Slot::volumePedal2), "Could not install two volume pedals");
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    values[index(Param::output)] = values[index(Param::protection)] = 0;
    values[index(Param::volumePedalOn)] = 1;
    values[index(Param::volumePosition)] = 50;
    auto duplicates = values;
    duplicates[index(Param::volumePosition)] = 80;
    std::array<float, 2048> left, right;
    left.fill(input[0]);
    right.fill(input[1]);
    engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, false);
    constexpr auto expectedGain = 0.125f * 0.512f;
    expect(std::abs(left.back() - input[0] * expectedGain) < 1.0e-6f
           && std::abs(right.back() - input[1] * expectedGain) < 1.0e-6f,
           "Serial routing did not apply both independent volume pedal settings");
}

void independentPedalSlots()
{
    using cyfrin::Param;
    using cyfrin::Slot;
    cyfrin::SignalRouting routing;
    auto order = cyfrin::defaultRackOrder;
    std::swap(order[order.size() - 1], order[order.size() - 2]);
    routing.restore({ order, cyfrin::slotBit(Slot::delay) });
    expect(routing.audioChain().order == order, "The last two slots changed order in the real-time snapshot");
    expect(cyfrin::SignalRouting::decodeRack(cyfrin::SignalRouting::encodeRack(order)) == order,
           "Version 3 rack order did not round-trip");

    expect(routing.insert(Slot::delay2, Slot::delay), "A second delay could not be inserted");
    const auto original = routing.audioChain();
    expect(routing.move(Slot::delay2, Slot::delay) && routing.undo() && routing.audioChain() == original,
           "Moving or undoing a copy changed its slot identity");
    expect(routing.remove(Slot::delay2) && routing.audioChain().contains(Slot::delay) && routing.undo(),
           "Removing a duplicate changed the original delay");
    expect(routing.audioChain() == original, "Undo did not restore the duplicate");

    auto primary = cyfrin::defaults();
    primary[cyfrin::index(Param::output)] = 0.0f;
    primary[cyfrin::index(Param::delayOn)] = 1.0f;
    primary[cyfrin::index(Param::delayTime)] = 100.0f;
    primary[cyfrin::index(Param::delayMix)] = 50.0f;
    primary[cyfrin::index(Param::delayFeedback)] = 0.0f;
    auto duplicate = primary;
    duplicate[cyfrin::index(Param::delayTime)] = 250.0f;
    cyfrin::Engine engine;
    engine.prepare(48000);
    std::vector<float> left(18000);
    left.front() = 0.25f;
    engine.processRack(left.data(), nullptr, left.size(), original.renderValues(primary),
                       original.renderValues(duplicate, true), original.order, 120.0, false);
    for (const auto delay : { 0u, 4800u, 12000u, 16800u })
        expect(std::abs(left[cyfrin::Engine::latency + delay] - 0.0625f) < 0.001f,
               "The two serial delays did not retain independent times or histories");
}

void parallelRoutingHistory()
{
    using namespace cyfrin;
    SignalRouting routing;
    const auto serial = routing.audioChain();
    expect(!routing.splitBefore(Slot::delay) && !routing.makeSerial(), "Invalid split entered history");
    expect(routing.splitBefore(Slot::amp) && routing.audioChain().parallel == ParallelSection { 1, 1, 0 },
           "Split did not leave a dry branch and serial stages on each side");
    expect(routing.moveToSection(Slot::cabinet, ChainSection::branchB) &&
           routing.audioChain().parallel == ParallelSection { 1, 1, 1 }, "Cabinet did not move into branch B");
    expect(routing.insert(Slot::delay, Slot::amp) && routing.insert(Slot::reverb),
           "Insertion in a branch or after the join failed");
    auto added = routing.audioChain();
    expect(added.parallel == ParallelSection { 1, 2, 1 } &&
           added.parallel.at(added.visiblePosition(Slot::reverb)) == ChainSection::after,
           "Anchored insertion left the branch or append entered a branch");
    expect(routing.move(Slot::delay, Slot::cabinet) && routing.replace(Slot::delay, Slot::delay2) &&
           routing.audioChain().parallel == ParallelSection { 1, 1, 2 }, "Reorder or replacement changed the wrong branch");
    expect(routing.undo() && routing.undo() && routing.audioChain() == added && routing.redo(),
           "Undo or redo lost the split or the original slot");
    expect(routing.remove(Slot::amp) && routing.audioChain().parallel.branchA == 0 && routing.undo(),
           "Removing a branch's last effect did not restore dry routing");
    expect(routing.makeSerial() && !routing.audioChain().parallel.active() && routing.undo()
           && routing.audioChain().parallel.active(), "Join or undo did not restore the expected topology");
    auto invalid = added;
    invalid.parallel.branchB = slotCount;
    routing.restore(invalid);
    expect(routing.audioChain() != invalid, "A split extending past the chain was accepted");
    routing.restore(serial);
    expect(routing.splitBefore(Slot::drive) && routing.moveToSection(Slot::drive, ChainSection::before)
           && routing.audioChain() == serial, "Moving the final branch module out left an empty split");

    auto order = defaultRackOrder;
    std::reverse(order.begin(), order.end());
    for (std::size_t start = 0; start <= slotCount; ++start)
        for (std::size_t a = 0; a <= slotCount - start; ++a)
            for (std::size_t b = 0; b <= slotCount - start - a; ++b)
            {
                const ParallelSection shape { start, a, b };
                if (!shape.valid(slotCount))
                    continue;
                const RackChain full { order, allSlots, shape };
                routing.restore(full);
                expect(routing.audioChain() == full && routing.audioChain().renderSection() == shape
                       && ParallelSection::decode(shape.encode()) == shape,
                       "A supported split or slot permutation failed to round-trip");
            }
}

void parallelRoutingAudio()
{
    using namespace cyfrin;
    const auto order = defaultRackOrder;
    auto values = defaults();
    for (auto enabled : effectSwitches)
        values[index(enabled)] = 0;
    values[index(Param::output)] = 0;

    // The second route straddles the 6-sample drive/amp stages and the 128-sample cabinet stage.
    for (const auto split : { ParallelSection { 2, 3, 0 }, ParallelSection { 2, 2, 1 }, ParallelSection { 2, 0, 3 } })
        for (const auto mix : { 0.0f, 50.0f, 100.0f })
        {
            values[index(Param::branchBlend)] = mix;
            Engine engine;
            engine.prepare(48000);
            std::array<float, 340> left {}, right {}, expectedLeft {}, expectedRight {};
            left[0] = expectedLeft[Engine::latency] = 0.25f;
            right[5] = expectedRight[Engine::latency + 5] = -0.5f;
            for (std::size_t offset = 0; offset < left.size(); offset += 17)
                engine.processRack(left.data() + offset, right.data() + offset, 17, values, {}, order, 120, false, split);
            expect(left == expectedLeft && right == expectedRight,
                   "The dry and compensated branches did not align at exactly the reported latency");
        }

    values[index(Param::branchBlend)] = 50;
    values[index(Param::delayOn)] = 1;
    values[index(Param::delayFeedback)] = 0;
    values[index(Param::delayMix)] = 50;
    values[index(Param::delayTime)] = 100;
    auto copy = values;
    copy[index(Param::delayTime)] = 250;
    SignalRouting routing;
    routing.restore({ order, slotBit(Slot::delay) | slotBit(Slot::delay2), { 0, 1, 1 } });
    const auto chain = routing.audioChain();
    Engine engine;
    engine.prepare(48000);
    std::vector<float> samples(18000);
    samples[0] = 0.25f;
    engine.processRack(samples.data(), nullptr, samples.size(), values, copy, chain.order, 120, false, chain.renderSection());
    expect(std::abs(samples[Engine::latency] - 0.125f) < 0.001f &&
           std::abs(samples[Engine::latency + 4800] - 0.0625f) < 0.001f &&
           std::abs(samples[Engine::latency + 12000] - 0.0625f) < 0.001f &&
           std::abs(samples[Engine::latency + 16800]) < 0.001f,
           "Parallel delays were chained or did not blend at the expected levels and times");

    // Repeated edits must keep the output aligned while the new delay lines warm up.
    Engine changing;
    changing.prepare(48000);
    const auto dry = RackChain { order, 0 }.renderValues(values);
    std::array<float, 3072> input {}, rendered {};
    for (std::size_t i = 0; i < input.size(); ++i)
        input[i] = rendered[i] = static_cast<float>(0.20 * std::sin(0.06 * static_cast<double>(i)));
    for (std::size_t offset = 0; offset < input.size(); offset += 32)
    {
        const ParallelSection split = offset < 512 || offset >= 2400 ? ParallelSection {}
            : offset < 656 ? ParallelSection { 2, 2, 1 } : ParallelSection { 0, 3, 7 };
        changing.processRack(rendered.data() + offset, nullptr, 32, dry, {}, order, 120, false, split);
    }
    expect(std::equal(rendered.begin() + Engine::latency, rendered.end(), input.begin()),
           "Live split edits leaked a stale sample or changed dry path latency");
}

void dualRigSnapshots()
{
    using namespace cyfrin;
    const RackChain original;
    auto order = defaultRackOrder;
    std::reverse(order.begin(), order.end());
    const RackChain parallel { order, allSlots, { 0, 8, 8 } };
    SignalRouting routing;
    std::atomic<bool> done { false };
    std::jthread writer([&]
    {
        for (unsigned i = 0; i < 20000; ++i)
            routing.restore(i % 2 == 0 ? original : parallel);
        done.store(true, std::memory_order_release);
    });
    do
    {
        const auto observed = routing.audioChain();
        expect(observed == original || observed == parallel, "Audio observed a partially published routing edit");
    } while (!done.load(std::memory_order_acquire));
    expect(routing.audioChain() == parallel, "Audio did not receive the last routing edit");

    const auto encoded = SignalRouting::encodeRack(defaultRackOrder);
    constexpr std::string_view legacy = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
    constexpr auto preNoiseSuppressorSlots = slotMaskFor(guitarSustainerSlotCount);
    constexpr auto preNoiseSuppressorMembership = "18446744073709551615:18014398509481983";
    expect(SignalRouting::decodeRack(encoded) == defaultRackOrder
           && SignalRouting::decodeMembership(SignalRouting::encodeMembership(allSlots), allSlots) == allSlots
           && SignalRouting::encodeMembership(preNoiseSuppressorSlots) == preNoiseSuppressorMembership
           && SignalRouting::decodeMembership(preNoiseSuppressorMembership, allSlots) == preNoiseSuppressorSlots
           && SignalRouting::decodeMembership("18446744073709551615", slotMaskFor(shimmerReverbSlotCount))
               == slotMaskFor(shimmerReverbSlotCount)
           && !SignalRouting::decodeMembership("18446744073709551616", allSlots)
           && !SignalRouting::decodeMembership("0:18014398509481984", preNoiseSuppressorSlots)
           && !SignalRouting::decodeMembership("0:9223372036854775808", allSlots)
           && !SignalRouting::decodeMembership("0::2", allSlots)
           && !SignalRouting::decodeMembership("0:2:", allSlots)
           && !SignalRouting::decodeMembership("0:2:1", allSlots)
           && !SignalRouting::decodeMembership("9223372036854775808", slotMaskFor(ambientReverbSlotCount)),
           "Expanded rack encoding did not preserve or validate the second membership word");
    const auto oldRack = SignalRouting::encodeRack(defaultRackOrder, acousticSimulatorSlotCount);
    expect(oldRack.ends_with("52535455") && SignalRouting::decodeRack(oldRack, acousticSimulatorSlotCount) == defaultRackOrder,
           "Version 65 rack order did not migrate with the transparent overdrive slots appended");
    const auto lucentRack = SignalRouting::encodeRack(defaultRackOrder, transparentOverdriveSlotCount);
    expect(lucentRack.ends_with("525354555657")
           && SignalRouting::decodeRack(lucentRack, transparentOverdriveSlotCount) == defaultRackOrder,
           "Version 66 rack order did not migrate with the blues overdrive slots appended");
    const auto briarRack = SignalRouting::encodeRack(defaultRackOrder, bluesOverdriveSlotCount);
    expect(briarRack.ends_with("5253545556575859")
           && SignalRouting::decodeRack(briarRack, bluesOverdriveSlotCount) == defaultRackOrder,
           "Version 67 rack order did not migrate with the mid-boost overdrive slots appended");
    const auto keystoneRack = SignalRouting::encodeRack(defaultRackOrder, midBoostOverdriveSlotCount);
    expect(keystoneRack.ends_with("52535455565758595a5b")
           && SignalRouting::decodeRack(keystoneRack, midBoostOverdriveSlotCount) == defaultRackOrder,
           "Version 68 rack order did not migrate with the British distortion slots appended");
    const auto redcrestRack = SignalRouting::encodeRack(defaultRackOrder, britishDistortionSlotCount);
    expect(redcrestRack.ends_with("52535455565758595a5b5c5d")
           && SignalRouting::decodeRack(redcrestRack, britishDistortionSlotCount) == defaultRackOrder,
           "Version 69 rack order did not migrate with the hard-clipping distortion slots appended");
    const auto rivetRack = SignalRouting::encodeRack(defaultRackOrder, hardClipDistortionSlotCount);
    expect(rivetRack.ends_with("52535455565758595a5b5c5d5e5f")
           && SignalRouting::decodeRack(rivetRack, hardClipDistortionSlotCount) == defaultRackOrder,
           "Version 70 rack order did not migrate with the modern distortion slots appended");
    const auto gravemarkRack = SignalRouting::encodeRack(defaultRackOrder, modernDistortionSlotCount);
    expect(gravemarkRack.ends_with("52535455565758595a5b5c5d5e5f6061")
           && SignalRouting::decodeRack(gravemarkRack, modernDistortionSlotCount) == defaultRackOrder,
           "Version 71 rack order did not migrate with the metal distortion slots appended");
    const auto slaglineRack = SignalRouting::encodeRack(defaultRackOrder, metalDistortionSlotCount);
    expect(slaglineRack.ends_with("52535455565758595a5b5c5d5e5f60616263")
           && SignalRouting::decodeRack(slaglineRack, metalDistortionSlotCount) == defaultRackOrder,
           "Version 72 rack order did not migrate with the silicon fuzz slots appended");
    const auto quillRack = SignalRouting::encodeRack(defaultRackOrder, siliconFuzzSlotCount);
    expect(quillRack.ends_with("52535455565758595a5b5c5d5e5f606162636465")
           && SignalRouting::decodeRack(quillRack, siliconFuzzSlotCount) == defaultRackOrder,
           "Version 73 rack order did not migrate with the germanium fuzz slots appended");
    const auto patinaRack = SignalRouting::encodeRack(defaultRackOrder, germaniumFuzzSlotCount);
    expect(patinaRack.ends_with("52535455565758595a5b5c5d5e5f6061626364656667")
           && SignalRouting::decodeRack(patinaRack, germaniumFuzzSlotCount) == defaultRackOrder,
           "Version 74 rack order did not migrate with the octave fuzz slots appended");
    const auto halationRack = SignalRouting::encodeRack(defaultRackOrder, octaveFuzzSlotCount);
    expect(halationRack.ends_with("52535455565758595a5b5c5d5e5f60616263646566676869")
           && SignalRouting::decodeRack(halationRack, octaveFuzzSlotCount) == defaultRackOrder,
           "Version 75 rack order did not migrate with the tube saturation slots appended");
    const auto filamentRack = SignalRouting::encodeRack(defaultRackOrder, tubeSaturationSlotCount);
    expect(filamentRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b")
           && SignalRouting::decodeRack(filamentRack, tubeSaturationSlotCount) == defaultRackOrder,
           "Version 76 rack order did not migrate with the tape saturation slots appended");
    const auto oxideRack = SignalRouting::encodeRack(defaultRackOrder, tapeSaturationSlotCount);
    expect(oxideRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d")
           && SignalRouting::decodeRack(oxideRack, tapeSaturationSlotCount) == defaultRackOrder,
           "Version 77 rack order did not migrate with the clean-to-crunch drive slots appended");
    const auto daybreakRack = SignalRouting::encodeRack(defaultRackOrder, cleanCrunchSlotCount);
    expect(daybreakRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f")
           && SignalRouting::decodeRack(daybreakRack, cleanCrunchSlotCount) == defaultRackOrder,
           "Version 78 rack order did not migrate with the optical compressor slots appended");
    const auto phosphorRack = SignalRouting::encodeRack(defaultRackOrder, opticalCompressorSlotCount);
    expect(phosphorRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f7071")
           && SignalRouting::decodeRack(phosphorRack, opticalCompressorSlotCount) == defaultRackOrder,
           "Version 79 rack order did not migrate with the FET compressor slots appended");
    const auto latchRack = SignalRouting::encodeRack(defaultRackOrder, fetCompressorSlotCount);
    expect(latchRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f70717273")
           && SignalRouting::decodeRack(latchRack, fetCompressorSlotCount) == defaultRackOrder,
           "Version 80 rack order did not migrate with the guitar sustainer slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * guitarSustainerSlotCount), guitarSustainerSlotCount)
               == defaultRackOrder,
           "Version 81 rack order did not migrate with the noise suppressor slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * noiseSuppressorSlotCount), noiseSuppressorSlotCount)
               == defaultRackOrder,
           "Version 82 rack order did not migrate with the volume pedal slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * volumePedalSlotCount), volumePedalSlotCount) == defaultRackOrder,
           "Version 83 rack order did not migrate with the expander slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * expanderSlotCount), expanderSlotCount) == defaultRackOrder,
           "Version 84 rack order did not migrate with the limiter slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy, shimmerReverbSlotCount) == defaultRackOrder,
           "Version 29 rack order did not migrate with the later reverb slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * reverseReverbSlotCount), reverseReverbSlotCount) == defaultRackOrder,
           "Version 30 rack order did not migrate with the convolution reverb slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * convolutionReverbSlotCount), convolutionReverbSlotCount) == defaultRackOrder,
           "Version 31 rack order did not migrate with the graphic EQ slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * graphicEqSlotCount), graphicEqSlotCount) == defaultRackOrder,
           "Version 32 rack order did not migrate with the ten-band EQ slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * tenBandEqSlotCount), tenBandEqSlotCount) == defaultRackOrder,
           "Version 33 rack order did not migrate with the high-pass slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * highPassSlotCount), highPassSlotCount) == defaultRackOrder,
           "Version 34 rack order did not migrate with the low-pass slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * lowPassSlotCount), lowPassSlotCount) == defaultRackOrder,
           "Version 35 rack order did not migrate with the wah slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * wahSlotCount), wahSlotCount) == defaultRackOrder,
           "Version 36 rack order did not migrate with the auto-wah slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * autoWahSlotCount), autoWahSlotCount) == defaultRackOrder,
           "Version 37 rack order did not migrate with the envelope filter slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * envelopeFilterSlotCount), envelopeFilterSlotCount) == defaultRackOrder,
           "Version 38 rack order did not migrate with the resonant filter slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * resonantFilterSlotCount), resonantFilterSlotCount) == defaultRackOrder,
           "Version 39 rack order did not migrate with the acoustic simulator slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, chorusSlotCount), chorusSlotCount) == defaultRackOrder,
           "Version 6 rack order did not migrate with the flanger slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, flangerSlotCount), flangerSlotCount) == defaultRackOrder,
           "Version 7 rack order did not migrate with the phaser slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, phaserSlotCount), phaserSlotCount) == defaultRackOrder,
           "Version 8 rack order did not migrate with the tremolo slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, tremoloSlotCount), tremoloSlotCount) == defaultRackOrder,
           "Version 9 rack order did not migrate with the harmonic tremolo slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, harmonicTremoloSlotCount), harmonicTremoloSlotCount) == defaultRackOrder,
           "Version 10 rack order did not migrate with the vibrato slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, vibratoSlotCount), vibratoSlotCount) == defaultRackOrder,
           "Version 11 rack order did not migrate with the rotary slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, rotarySlotCount), rotarySlotCount) == defaultRackOrder,
           "Version 12 rack order did not migrate with the optical vibe slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, vibeSlotCount), vibeSlotCount) == defaultRackOrder,
           "Version 13 rack order did not migrate with the auto-pan slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, autoPanSlotCount), autoPanSlotCount) == defaultRackOrder,
           "Version 14 rack order did not migrate with the bucket-brigade delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, bucketBrigadeSlotCount), bucketBrigadeSlotCount) == defaultRackOrder,
           "Version 15 rack order did not migrate with the tape echo slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, tapeEchoSlotCount), tapeEchoSlotCount) == defaultRackOrder,
           "Version 16 rack order did not migrate with the ping-pong delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, pingPongSlotCount), pingPongSlotCount) == defaultRackOrder,
           "Version 17 rack order did not migrate with the reverse delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, reverseDelaySlotCount), reverseDelaySlotCount) == defaultRackOrder,
           "Version 18 rack order did not migrate with the multi-tap delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, multiTapSlotCount), multiTapSlotCount) == defaultRackOrder,
           "Version 19 rack order did not migrate with the ducking delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, duckingDelaySlotCount), duckingDelaySlotCount) == defaultRackOrder,
           "Version 20 rack order did not migrate with the modulated delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, modulatedDelaySlotCount), modulatedDelaySlotCount) == defaultRackOrder,
           "Version 21 rack order did not migrate with the shimmer delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, shimmerDelaySlotCount), shimmerDelaySlotCount) == defaultRackOrder,
           "Version 22 rack order did not migrate with the room reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, roomReverbSlotCount), roomReverbSlotCount) == defaultRackOrder,
           "Version 23 rack order did not migrate with the plate reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, plateReverbSlotCount), plateReverbSlotCount) == defaultRackOrder,
           "Version 24 rack order did not migrate with the spring reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, springReverbSlotCount), springReverbSlotCount) == defaultRackOrder,
           "Version 25 rack order did not migrate with the chamber reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, chamberReverbSlotCount), chamberReverbSlotCount) == defaultRackOrder,
           "Version 26 rack order did not migrate with the cathedral reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, cathedralReverbSlotCount), cathedralReverbSlotCount) == defaultRackOrder,
           "Version 27 rack order did not migrate with the ambient reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, ambientReverbSlotCount), ambientReverbSlotCount) == defaultRackOrder,
           "Version 28 rack order did not migrate with the shimmer reverb slots appended");
    constexpr auto olderOrder = 0xDCBA9876543210ull;
    expect(SignalRouting::decodeLegacyRack(olderOrder, pedalCopySlotCount) == defaultRackOrder &&
           SignalRouting::decodeLegacyRack(0xFEDCBA9876543210ull, dualRigSlotCount) == defaultRackOrder &&
           ParallelSection::decode(0x221, 4) == ParallelSection { 1, 2, 2 } &&
           ParallelSection::decode(0x841, 5) == ParallelSection { 1, 2, 2 } &&
           ParallelSection::decode(0x207f, 6) == ParallelSection { 63, 1, 2 } &&
           ParallelSection::decode(ParallelSection{ 0, slotCount, 0 }.encode()) == ParallelSection { 0, slotCount, 0 } &&
           ParallelSection::decode(ParallelSection{ 0, 0, slotCount }.encode()) == ParallelSection { 0, 0, slotCount },
           "Legacy topology migration or the full-width branch encoding failed");
    const auto truncated = encoded.substr(0, encoded.size() - 2);
    expect(!SignalRouting::decodeRack(truncated) &&
           !SignalRouting::decodeRack(truncated + encoded.substr(0, 2)) &&
           !SignalRouting::decodeRack(truncated + ".1") &&
           !SignalRouting::decodeRack(truncated + "ff") &&
           !SignalRouting::decodeLegacyRack("0123456789abcdefgi", chorusSlotCount), "Invalid expanded routes were accepted");

    SignalRouting edits;
    edits.restore({ defaultRackOrder, 0 });
    expect(edits.insert(Slot::reverseReverb) && edits.insert(Slot::reverseReverb2, Slot::reverseReverb)
           && edits.remove(Slot::reverseReverb2) && edits.undo(), "The second membership word could not track rack edits");
    const auto restored = edits.audioPlayback();
    expect(restored.chain.contains(Slot::reverseReverb) && restored.chain.contains(Slot::reverseReverb2)
           && restored.chain.included.count() == 2
           && restored.removalRevisions[index(Slot::reverseReverb2)] == 1,
           "Undo lost a high slot or its recorded removal");
}

void dualRigAudio()
{
    using namespace cyfrin;
    auto order = defaultRackOrder;
    auto position = order.begin();
    for (const auto slot : { Slot::amp, Slot::cabinet, Slot::amp2, Slot::cabinet2 })
    {
        const auto source = std::find(position, order.end(), slot);
        std::rotate(position, source, std::next(source));
        ++position;
    }
    const RackChain chain { order, slotBit(Slot::amp) | slotBit(Slot::cabinet) | slotBit(Slot::amp2) | slotBit(Slot::cabinet2),
                            { 0, 2, 2 } };
    expect(chain.valid(), "Dual-rig fixture did not create two complete branches");

    const std::array primaryIr { 0.80f, 0.0f, -0.15f };
    const std::array secondIr { 0.40f, 0.20f, 0.13f, 0.0f, 0.1f };
    auto primary = defaults();
    primary[index(Param::output)] = 0;
    primary[index(Param::ampGain)] = 15;
    primary[index(Param::ampMaster)] = -4;
    primary[index(Param::cabLevel)] = -6.5f;
    auto second = primary;
    second[index(Param::ampGain)] = 88;
    second[index(Param::cabLowCut)] = 184;
    second[index(Param::cabLevel)] = 2.0f;

    using Block = std::array<float, 2048>;
    Block input {};
    for (std::size_t i = 0; i < 900; ++i)
        input[i] = static_cast<float>(0.18 * std::sin(0.053 * static_cast<double>(i)));

    const auto inIsolation = [&](Values values, std::span<const float> ir)
    {
        Engine engine;
        engine.prepare(48000, ir);
        auto audio = input;
        engine.process(audio.data(), nullptr, audio.size(), chain.renderValues(values));
        return audio;
    };
    const auto dual = [&](float b, bool replaceSecond, bool stereoOutput = false)
    {
        Engine engine;
        Engine::RigAssets assets;
        assets.cabinets[0] = Engine::prepareCabinet(48000, primaryIr);
        assets.cabinets[1] = Engine::prepareCabinet(48000, replaceSecond ? std::span<const float>(primaryIr)
                                                                       : std::span<const float>(secondIr));
        engine.prepareRig(48000, std::move(assets));
        auto a = primary;
        a[index(Param::branchBlend)] = b;
        a[index(Param::cabPan)] = -100.0f;
        auto rightBranch = second;
        rightBranch[index(Param::cabPan)] = 100.0f;
        const auto render = [&](Block& left, float* right)
        {
            engine.processRack(left.data(), right, left.size(), chain.renderValues(a),
                               chain.renderValues(rightBranch, true), order, 120, false, chain.renderSection());
        };
        if (replaceSecond)
        {
            engine.publishCabinet(Engine::prepareCabinet(48000, secondIr), Slot::cabinet2);
            Block silence {};
            render(silence, nullptr);
        }
        auto audio = std::array{ input, input };
        render(audio[0], stereoOutput ? audio[1].data() : nullptr);
        return audio;
    };

    const auto a = dual(0, false)[0];
    const auto b = dual(100, false)[0];
    const auto mixed = dual(50, false)[0];
    const auto swapped = dual(100, true)[0];
    const auto stereo = dual(50, false, true);
    const auto expectedA = inIsolation(primary, primaryIr);
    const auto expectedB = inIsolation(second, secondIr);
    float difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        expect(std::abs(a[i] - expectedA[i]) < 0.0001f && std::abs(b[i] - expectedB[i]) < 0.0001f,
               "The two complete rigs did not match their independent, latency-aligned chains");
        expect(std::abs(mixed[i] - std::lerp(a[i], b[i], 0.5f)) < 0.0001f,
               "Independent dual rigs did not blend coherently");
        expect(std::abs(swapped[i] - b[i]) < 0.0001f, "Replacing the second cabinet affected the wrong rig");
        expect(std::abs(stereo[0][i] - 0.5f * expectedA[i]) < 0.0001f
               && std::abs(stereo[1][i] - 0.5f * expectedB[i]) < 0.0001f,
               "The split cabinet rig leaked across channels or changed the branch latency");
        difference += std::abs(a[i] - b[i]);
    }
    expect(difference > 1.0f, "Distinct amp and cabinet settings produced indistinguishable branches");
}

void vintageCleanAmplifier()
{
    using namespace cyfrin;
    constexpr auto rate = 48000u;
    auto settings = defaults();
    settings[index(Param::ampGain)] = 15.0f;
    settings[index(Param::ampSag)] = 10.0f;
    settings[index(Param::ampMaster)] = 0.0f;
    const auto measure = [&](const Values& values, double frequency, float amplitude)
    {
        VintageCleanAmplifier amp;
        amp.prepare(rate);
        amp.configure(values, true);
        double square = 0.0;
        for (unsigned frame = 0; frame < rate / 4; ++frame)
        {
            const auto tone = amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * frequency * frame / rate));
            const auto output = amp.process({ tone, 0.0f });
            expect(output[1] == 0.0f, "Harbor leaked into the other stereo channel");
            if (frame >= rate / 8)
                square += output[0] * output[0];
        }
        return std::sqrt(square / (rate / 8));
    };
    const auto clean = measure(settings, 440.0, 0.03f);
    expect(clean > 0.009 && clean < 0.035, "Harbor's low-gain response lost headroom or audibility");
    const auto loud = measure(settings, 440.0, 0.12f);
    expect(loud > clean * 3.8 && loud < clean * 4.1, "Harbor did not retain clean picking dynamics");
    auto changed = settings;
    changed[index(Param::ampGain)] = 100.0f;
    expect(measure(changed, 440.0, 0.03f) > clean * 2.5, "Harbor's Gain control did not drive the preamp");
    const auto driven = measure(changed, 440.0, 0.55f);
    changed[index(Param::ampSag)] = 100.0f;
    expect(measure(changed, 440.0, 0.55f) < driven * 0.90, "Harbor's Sag control did not compress sustained peaks");
    changed = settings;
    changed[index(Param::ampMaster)] = -6.0f;
    expect(std::abs(measure(changed, 440.0, 0.03f) / clean - dbToGain(-6.0f)) < 0.001,
           "Harbor's Master trim did not match the specified gain");
    for (const auto [control, frequency] : { std::pair { Param::ampBass, 110.0 }, { Param::ampMiddle, 780.0 },
                                             { Param::ampTreble, 5700.0 }, { Param::ampPresence, 7700.0 } })
    {
        changed = settings;
        changed[index(control)] = 9.0f;
        expect(measure(changed, frequency, 0.03f) > measure(settings, frequency, 0.03f) * 1.20,
               "A Harbor tone control did not shape its active band");
    }

    settings[index(Param::ampOn)] = 1;
    settings[index(Param::input)] = settings[index(Param::output)] = settings[index(Param::protection)] = 0;
    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(Slot::amp) });
    const auto playback = routing.audioPlayback();
    Engine amp;
    amp.prepare(rate);
    auto renderBlock = [&](unsigned start, Values values)
    {
        std::array<float, 256> samples {};
        for (unsigned i = 0; i < samples.size(); ++i)
            samples[i] = 0.08f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 320.0 * (start + i) / rate));
        amp.processRack(samples.data(), nullptr, samples.size(), values, values, playback, 120.0, false);
        return samples;
    };
    float last = 0;
    std::array<float, ampModelNames.size() + 1> modelSequence {};
    for (std::size_t i = 0; i < ampModelNames.size(); ++i)
        modelSequence[i] = static_cast<float>(i);
    for (unsigned block = 0; block < modelSequence.size() * 8; ++block)
    {
        settings[index(Param::ampModel)] = modelSequence[block / 8];
        for (const auto sample : renderBlock(block * 256, settings))
        {
            expect(std::isfinite(sample) && std::abs(sample - last) < 0.03f, "An amp model switch caused a discontinuity");
            last = sample;
        }
    }
}

void ampVoicingControls()
{
    using namespace cyfrin;
    const auto measure = [](auto amp, const Values& values, double rate, float frequency, float amplitude)
    {
        amp.prepare(rate);
        amp.configure(values, true);
        double square = 0.0;
        const auto frames = static_cast<unsigned>(rate / 5);
        for (unsigned i = 0; i < frames; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
            const auto output = amp.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
            expect(output[1] == 0.0f, "An amp voicing control leaked into the opposite channel");
            if (i >= frames / 2)
                square += output[0] * output[0];
        }
        return std::sqrt(square / (frames / 2));
    };

    auto flat = defaults();
    for (const auto parameter : { Param::ampBass, Param::ampMiddle, Param::ampTreble, Param::ampPresence,
                                  Param::ampSag, Param::ampMaster })
        flat[index(parameter)] = 0.0f;
    flat[index(Param::ampGain)] = 12.0f;
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
    {
        auto shaped = flat;
        shaped[index(Param::ampDepth)] = 9.0f;
        expect(measure(ValveAmplifier {}, shaped, rate, 100.0f, 0.03f)
               > measure(ValveAmplifier {}, flat, rate, 100.0f, 0.03f) * 1.75,
               "Vesper Depth did not add low-end weight");
        expect(measure(ValveAmplifier {}, shaped, rate, 3600.0f, 0.03f)
               < measure(ValveAmplifier {}, flat, rate, 3600.0f, 0.03f) * 1.03,
               "Vesper Depth changed the high band");

        auto soft = flat;
        soft[index(Param::ampHeadroom)] = 0.0f;
        shaped = flat;
        shaped[index(Param::ampHeadroom)] = 100.0f;
        const auto quietRatio = measure(VintageCleanAmplifier {}, soft, rate, 220.0f, 0.018f)
                                / measure(VintageCleanAmplifier {}, shaped, rate, 220.0f, 0.018f);
        expect(std::abs(quietRatio - 1.0) < 0.001, "Harbor Headroom changed the clean gain");
        soft[index(Param::ampGain)] = shaped[index(Param::ampGain)] = 80.0f;
        expect(measure(VintageCleanAmplifier {}, soft, rate, 220.0f, 0.72f)
               < measure(VintageCleanAmplifier {}, shaped, rate, 220.0f, 0.72f) * 0.85,
               "Harbor Headroom did not change power-stage clipping");

        auto dark = flat;
        dark[index(Param::ampBright)] = 0.0f;
        expect(measure(BlackPanelAmplifier {}, flat, rate, 4700.0f, 0.035f)
               > measure(BlackPanelAmplifier {}, dark, rate, 4700.0f, 0.035f) * 1.22,
               "Sterling Bright did not lift the high band at low gain");
        expect(measure(BlackPanelAmplifier {}, flat, rate, 100.0f, 0.035f)
               < measure(BlackPanelAmplifier {}, dark, rate, 100.0f, 0.035f) * 1.02,
               "Sterling Bright changed the low band");
        const auto middle = measure(BlackPanelAmplifier {}, dark, rate, 530.0f, 0.035f);
        expect(middle < measure(BlackPanelAmplifier {}, dark, rate, 160.0f, 0.035f) * 0.75,
               "Sterling lost its mid scoop");
        auto pushed = dark;
        pushed[index(Param::ampGain)] = 100.0f;
        const auto highGain = measure(BlackPanelAmplifier {}, pushed, rate, 4700.0f, 0.035f);
        pushed[index(Param::ampBright)] = 1.0f;
        expect(measure(BlackPanelAmplifier {}, pushed, rate, 4700.0f, 0.035f) == highGain,
               "Sterling Bright did not taper out as gain increased");

        shaped = flat;
        shaped[index(Param::ampChime)] = 1.0f;
        const auto crownlineLow = measure(ClassAAmplifier {}, flat, rate, 145.0f, 0.025f);
        const auto crownlineHigh = measure(ClassAAmplifier {}, flat, rate, 6100.0f, 0.025f);
        const auto chimeHigh = measure(ClassAAmplifier {}, shaped, rate, 6100.0f, 0.025f);
        expect(chimeHigh > crownlineHigh * 1.65 && measure(ClassAAmplifier {}, shaped, rate, 145.0f, 0.025f) < crownlineLow * 1.02,
               "Crownline Chime did not selectively increase high-frequency gain");
        shaped[index(Param::ampCut)] = 100.0f;
        expect(measure(ClassAAmplifier {}, shaped, rate, 6100.0f, 0.025f) < chimeHigh * 0.34
               && measure(ClassAAmplifier {}, shaped, rate, 145.0f, 0.025f) > crownlineLow * 0.98,
               "Crownline Cut did not reduce the high band with Chime on while preserving bass");

        ClassAAmplifier classA;
        classA.prepare(rate);
        classA.configure(shaped, true);
        float previous = 0.0f;
        for (unsigned i = 0; i < static_cast<unsigned>(rate / 8); ++i)
        {
            if (i % 619 == 0)
            {
                shaped[index(Param::ampChime)] = 1.0f - shaped[index(Param::ampChime)];
                shaped[index(Param::ampCut)] = shaped[index(Param::ampChime)] * 100.0f;
                classA.configure(shaped, false);
            }
            const auto phase = 2.0 * std::numbers::pi * 440.0 * i / rate;
            const auto output = classA.process({ 0.14f * static_cast<float>(std::sin(phase)), 0.0f });
            expect(std::abs(output[0] - previous) < 0.035f, "Crownline voicing automation caused a discontinuity");
            previous = output[0];
        }

        auto brightChannel = flat;
        brightChannel[index(Param::ampChannelMix)] = 100.0f;
        auto blendedChannels = flat;
        blendedChannels[index(Param::ampChannelMix)] = 50.0f;
        const auto normalTop = measure(VintageCrunchAmplifier {}, flat, rate, 5400.0f, 0.024f);
        const auto brightTop = measure(VintageCrunchAmplifier {}, brightChannel, rate, 5400.0f, 0.024f);
        const auto blendTop = measure(VintageCrunchAmplifier {}, blendedChannels, rate, 5400.0f, 0.024f);
        expect(brightTop > normalTop * 2.0 && blendTop > normalTop * 1.2 && blendTop < brightTop * 0.90,
               "Rookwell did not blend both input channels across the Channel mix range");
        expect(measure(VintageCrunchAmplifier {}, brightChannel, rate, 100.0f, 0.024f)
               < measure(VintageCrunchAmplifier {}, flat, rate, 100.0f, 0.024f) * 0.80,
               "The Rookwell Bright channel did not reduce the lows relative to Normal");

        auto boosted = blendedChannels;
        boosted[index(Param::ampBoost)] = 1.0f;
        const auto gainAtLowLevel = measure(VintageCrunchAmplifier {}, boosted, rate, 440.0f, 0.015f)
                                  / measure(VintageCrunchAmplifier {}, blendedChannels, rate, 440.0f, 0.015f);
        const auto gainAtHighLevel = measure(VintageCrunchAmplifier {}, boosted, rate, 440.0f, 0.75f)
                                   / measure(VintageCrunchAmplifier {}, blendedChannels, rate, 440.0f, 0.75f);
        expect(gainAtLowLevel > 1.75 && gainAtHighLevel > 1.0 && gainAtHighLevel < gainAtLowLevel * 0.83,
               "Rookwell Boost did not drive the nonlinear stage before Master");

        VintageCrunchAmplifier crunch;
        crunch.prepare(rate);
        crunch.configure(blendedChannels, true);
        previous = 0.0f;
        for (unsigned i = 0; i < static_cast<unsigned>(rate / 8); ++i)
        {
            if (i % 619 == 0)
            {
                blendedChannels[index(Param::ampBoost)] = 1.0f - blendedChannels[index(Param::ampBoost)];
                blendedChannels[index(Param::ampChannelMix)] = 100.0f * blendedChannels[index(Param::ampBoost)];
                crunch.configure(blendedChannels, false);
            }
            const auto phase = 2.0 * std::numbers::pi * 440.0 * i / rate;
            const auto output = crunch.process({ 0.12f * static_cast<float>(std::sin(phase)), 0.0f });
            expect(std::abs(output[0] - previous) < 0.045f, "Rookwell voicing automation caused a discontinuity");
            previous = output[0];
        }

        auto damped = flat;
        damped[index(Param::ampDamping)] = 100.0f;
        const auto bassAtMax = measure(ClassicRockAmplifier {}, damped, rate, 105.0f, 0.021f);
        const auto bassAtMin = measure(ClassicRockAmplifier {}, flat, rate, 105.0f, 0.021f);
        const auto trebleAtMax = measure(ClassicRockAmplifier {}, damped, rate, 5100.0f, 0.021f);
        const auto trebleAtMin = measure(ClassicRockAmplifier {}, flat, rate, 5100.0f, 0.021f);
        expect(bassAtMax < bassAtMin * 0.68 && bassAtMax > bassAtMin * 0.50
               && std::abs(trebleAtMax / trebleAtMin - 1.0) < 0.035,
               "Northwick Damping did not apply frequency-selective negative feedback");

        auto lead = flat;
        lead[index(Param::ampLead)] = 1.0f;
        const auto leadBass = measure(ClassicRockAmplifier {}, lead, rate, 82.0f, 0.019f)
                            / measure(ClassicRockAmplifier {}, flat, rate, 82.0f, 0.019f);
        const auto leadMid = measure(ClassicRockAmplifier {}, lead, rate, 950.0f, 0.019f)
                           / measure(ClassicRockAmplifier {}, flat, rate, 950.0f, 0.019f);
        expect(leadMid > 1.95 && leadMid > leadBass * 1.6,
               "Northwick Lead did not concentrate the added gain above the bass range");

        ClassicRockAmplifier rock;
        rock.prepare(rate);
        rock.configure(damped, true);
        previous = 0.0f;
        for (unsigned i = 0; i < static_cast<unsigned>(rate / 8); ++i)
        {
            if (i % 619 == 0)
            {
                damped[index(Param::ampLead)] = 1.0f - damped[index(Param::ampLead)];
                damped[index(Param::ampDamping)] = 100.0f * damped[index(Param::ampLead)];
                rock.configure(damped, false);
            }
            const auto phase = 2.0 * std::numbers::pi * 440.0 * i / rate;
            const auto output = rock.process({ 0.12f * static_cast<float>(std::sin(phase)), 0.0f });
            expect(std::abs(output[0] - previous) < 0.05f, "Northwick voicing automation caused a discontinuity");
            previous = output[0];
        }

        auto focused = flat;
        focused[index(Param::ampFocus)] = 100.0f;
        const auto focusLift = [&](float frequency)
        {
            return measure(HotRoddedLeadAmplifier {}, focused, rate, frequency, 0.008f)
                 / measure(HotRoddedLeadAmplifier {}, flat, rate, frequency, 0.008f);
        };
        const auto midLift = focusLift(950.0f);
        expect(midLift > 2.15 && midLift > 1.75 * std::max(focusLift(100.0f), focusLift(5600.0f)),
               "Loxley Focus did not concentrate the gain around 950 Hz");

        auto stacked = flat;
        stacked[index(Param::ampCascade)] = 1.0f;
        const auto cascadeLift = [&](float amplitude)
        {
            return measure(HotRoddedLeadAmplifier {}, stacked, rate, 440.0f, amplitude)
                 / measure(HotRoddedLeadAmplifier {}, flat, rate, 440.0f, amplitude);
        };
        const auto softLift = cascadeLift(0.009f);
        expect(softLift > 1.9 && cascadeLift(0.44f) < 0.8 * softLift,
               "Loxley Cascade did not increase gain and compress stronger signals");

        HotRoddedLeadAmplifier loxley;
        loxley.prepare(rate);
        loxley.configure(flat, true);
        previous = 0.0f;
        for (unsigned i = 0; i < static_cast<unsigned>(rate / 8); ++i)
        {
            if (i % 619 == 0)
                loxley.configure(i % 1238 == 0 ? stacked : focused, false);
            const auto phase = 2.0 * std::numbers::pi * 440.0 * i / rate;
            const auto output = loxley.process({ 0.12f * static_cast<float>(std::sin(phase)), 0.0f });
            expect(std::abs(output[0] - previous) < 0.06f && output[1] == 0.0f,
                   "Loxley voicing automation caused a discontinuity or leaked across channels");
            previous = output[0];
        }

        auto full = flat;
        full[index(Param::ampFat)] = 1.0f;
        const auto fatLift = [&](float frequency)
        {
            return measure(BoutiqueBluesAmplifier {}, full, rate, frequency, 0.008f)
                 / measure(BoutiqueBluesAmplifier {}, flat, rate, frequency, 0.008f);
        };
        const auto lowMidLift = fatLift(390.0f);
        expect(lowMidLift > 1.6 && lowMidLift > std::max(fatLift(65.0f), fatLift(5200.0f)) * 1.25,
               "Juniper Fat did not concentrate the lift in the low mids");

        auto charged = flat;
        charged[index(Param::ampBloom)] = 100.0f;
        BoutiqueBluesAmplifier juniper;
        juniper.prepare(rate);
        juniper.configure(charged, true);
        const auto frames = [rate](double seconds) { return static_cast<unsigned>(std::lround(rate * seconds)); };
        const auto tone = [rate](unsigned i)
        {
            return static_cast<float>(std::sin(2.0 * std::numbers::pi * 440.0 * i / rate));
        };
        for (unsigned i = 0; i < frames(0.25); ++i)
            expect(juniper.process({ 0.8f * tone(i), 0.0f })[1] == 0.0f, "Juniper bias charge leaked to the other channel");
        for (unsigned i = 0; i < frames(0.018); ++i)
            juniper.process({});
        std::array<double, 2> initial {}, recovered {};
        for (unsigned i = 0; i < frames(0.54); ++i)
        {
            const auto probe = tone(i);
            const auto output = juniper.process({ 0.025f * probe, 0.025f * probe });
            if (i >= frames(0.015) && i < frames(0.055))
                for (std::size_t channel = 0; channel < output.size(); ++channel)
                    initial[channel] += output[channel] * probe;
            if (i >= frames(0.50))
                for (std::size_t channel = 0; channel < output.size(); ++channel)
                    recovered[channel] += output[channel] * probe;
        }
        expect(initial[0] < initial[1] * 0.96 && std::abs(recovered[0] / recovered[1] - 1.0) < 0.004,
               "Juniper Bloom did not compress the first notes after a hard attack and recover between notes");

        previous = 0.0f;
        for (unsigned i = 0; i < frames(0.12); ++i)
        {
            if (i % 619 == 0)
                juniper.configure(i % 1238 == 0 ? full : charged, false);
            const auto output = juniper.process({ 0.10f * tone(i), 0.0f });
            expect(std::abs(output[0] - previous) < 0.055f, "Juniper voicing automation caused a discontinuity");
            previous = output[0];
        }

        auto sustained = flat;
        sustained[index(Param::ampSustain)] = 100.0f;
        const auto sustainLift = [&](float amplitude)
        {
            return measure(BoutiqueMelodicLeadAmplifier {}, sustained, rate, 440.0f, amplitude)
                 / measure(BoutiqueMelodicLeadAmplifier {}, flat, rate, 440.0f, amplitude);
        };
        expect(sustainLift(0.008f) > 2.0 && sustainLift(0.55f) < 0.90,
               "Orison Sustain did not lift quiet notes and compress harder playing");

        auto softened = flat;
        softened[index(Param::ampSilk)] = 1.0f;
        const auto silkResponse = [&](float frequency)
        {
            return measure(BoutiqueMelodicLeadAmplifier {}, softened, rate, frequency, 0.015f)
                 / measure(BoutiqueMelodicLeadAmplifier {}, flat, rate, frequency, 0.015f);
        };
        expect(silkResponse(5600.0f) < 0.66 && std::abs(silkResponse(180.0f) - 1.0) < 0.02,
               "Orison Silk did not selectively soften the upper range");

        BoutiqueMelodicLeadAmplifier orison;
        orison.prepare(rate);
        orison.configure(flat, true);
        previous = 0.0f;
        for (unsigned i = 0; i < frames(0.12); ++i)
        {
            if (i % 619 == 0)
                orison.configure(i % 1238 == 0 ? sustained : softened, false);
            const auto output = orison.process({ 0.10f * tone(i), 0.0f });
            expect(std::abs(output[0] - previous) < 0.055f && output[1] == 0.0f,
                   "Orison voicing automation caused a discontinuity or leaked across channels");
            previous = output[0];
        }

        auto progressive = flat;
        progressive[index(Param::ampGain)] = 70.0f;
        progressive[index(Param::ampLowDrive)] = 0.0f;
        auto heavy = progressive;
        heavy[index(Param::ampLowDrive)] = 100.0f;
        const auto lowDriveLift = [&](float frequency, float amplitude)
        {
            return measure(ProgressiveMetalAmplifier {}, heavy, rate, frequency, amplitude)
                 / measure(ProgressiveMetalAmplifier {}, progressive, rate, frequency, amplitude);
        };
        const auto bassLift = lowDriveLift(68.0f, 0.012f);
        expect(bassLift > 1.45 && std::abs(lowDriveLift(2800.0f, 0.012f) - 1.0) < 0.045,
               "Strata Low Drive did not isolate the lower preamp band");
        expect(lowDriveLift(68.0f, 0.52f) < bassLift * 0.89,
               "Strata Low Drive did not compress harder low-string attacks");

        auto contoured = progressive;
        contoured[index(Param::ampContour)] = 1.0f;
        const auto contourResponse = [&](float frequency)
        {
            return measure(ProgressiveMetalAmplifier {}, contoured, rate, frequency, 0.012f)
                 / measure(ProgressiveMetalAmplifier {}, progressive, rate, frequency, 0.012f);
        };
        expect(contourResponse(360.0f) < 0.60 && contourResponse(68.0f) > 0.96 && contourResponse(3600.0f) > 0.98,
               "Strata Contour did not scoop the low mids while retaining bass and highs");

        ProgressiveMetalAmplifier strata;
        strata.prepare(rate);
        strata.configure(progressive, true);
        previous = 0.0f;
        for (unsigned i = 0; i < frames(0.12); ++i)
        {
            if (i % 619 == 0)
                strata.configure(i % 1238 == 0 ? heavy : contoured, false);
            const auto output = strata.process({ 0.08f * tone(i), 0.0f });
            expect(std::abs(output[0] - previous) < 0.075f && output[1] == 0.0f,
                   "Strata voicing automation caused a discontinuity or leaked across channels");
            previous = output[0];
        }

        auto neutral = flat;
        neutral[index(Param::ampWarmth)] = 0.0f;
        auto warm = neutral;
        warm[index(Param::ampWarmth)] = 100.0f;
        const auto tilt = [&](float frequency)
        {
            return measure(JazzCleanAmplifier {}, warm, rate, frequency, 0.012f)
                 / measure(JazzCleanAmplifier {}, neutral, rate, frequency, 0.012f);
        };
        expect(tilt(105.0f) > 1.36 && tilt(5200.0f) < 0.74,
               "Marlow Warmth did not tilt the spectrum toward the lower register");

        auto padded = neutral;
        padded[index(Param::ampPad)] = 1.0f;
        const auto attenuation = measure(JazzCleanAmplifier {}, padded, rate, 440.0f, 0.012f)
                               / measure(JazzCleanAmplifier {}, neutral, rate, 440.0f, 0.012f);
        expect(std::abs(attenuation - dbToGain(-6.0f)) < 0.001,
               "Marlow Pad did not attenuate the input by 6 dB");

        const auto thirdHarmonic = [&](auto amp, Values settings, float gain, float amplitude)
        {
            amp.prepare(rate);
            settings[index(Param::ampGain)] = gain;
            amp.configure(settings, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < frames(0.2); ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * 220.0 * i / rate;
                const auto output = amp.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f })[0];
                if (i >= frames(0.1))
                {
                    fundamental += static_cast<double>(output) * std::polar(1.0, phase);
                    third += static_cast<double>(output) * std::polar(1.0, 3.0 * phase);
                }
            }
            return std::abs(third) / std::abs(fundamental);
        };
        const auto drivenHarmonics = thirdHarmonic(JazzCleanAmplifier {}, neutral, 70.0f, 0.75f);
        expect(thirdHarmonic(JazzCleanAmplifier {}, neutral, 28.0f, 0.30f) < 0.006 && drivenHarmonics > 0.03
               && thirdHarmonic(JazzCleanAmplifier {}, padded, 70.0f, 0.75f) < drivenHarmonics * 0.35,
               "Marlow lost clean headroom or applied Pad after the nonlinear stages");

        JazzCleanAmplifier marlow;
        marlow.prepare(rate);
        marlow.configure(neutral, true);
        previous = 0.0f;
        for (unsigned i = 0; i < frames(0.12); ++i)
        {
            if (i % 619 == 0)
                marlow.configure(i % 1238 == 0 ? warm : padded, false);
            const auto output = marlow.process({ 0.10f * tone(i), 0.0f });
            expect(std::abs(output[0] - previous) < 0.035f && output[1] == 0.0f,
                   "Marlow voicing automation caused a discontinuity or leaked across channels");
            previous = output[0];
        }

        auto notched = flat;
        notched[index(Param::ampNotch)] = 1.0f;
        const auto notchResponse = [&](const Values& values, float frequency)
        {
            return measure(AcousticPreamplifier {}, values, rate, frequency, 0.016f)
                 / measure(AcousticPreamplifier {}, flat, rate, frequency, 0.016f);
        };
        for (const auto frequency : { 75.0f, 220.0f, 470.0f, 800.0f })
        {
            notched[index(Param::ampNotchFrequency)] = frequency;
            expect(notchResponse(notched, frequency) < 0.031,
                   "Alder did not attenuate the frequency selected by its notch");
        }
        expect(notchResponse(notched, 220.0f) > 0.998 && notchResponse(notched, 2600.0f) > 0.998,
               "Alder Notch reduced frequencies outside its target band");
        auto bypassedNotch = notched;
        bypassedNotch[index(Param::ampNotch)] = 0.0f;
        expect(notchResponse(bypassedNotch, 800.0f) == 1.0,
               "Alder changed its response with Notch off");

        AcousticPreamplifier alder;
        alder.prepare(rate);
        alder.configure(flat, true);
        previous = 0.0f;
        for (unsigned i = 0; i < frames(0.20); ++i)
        {
            if (i % 619 == 0)
            {
                notched[index(Param::ampNotchFrequency)] = i % 1238 == 0 ? 75.0f : 800.0f;
                notched[index(Param::ampNotch)] = i % 1857 == 0 ? 0.0f : 1.0f;
                alder.configure(notched, false);
            }
            const auto output = alder.process({ 0.10f * tone(i), 0.0f });
            expect(std::abs(output[0] - previous) < 0.030f && output[1] == 0.0f,
                   "Alder notch automation caused a discontinuity or leaked across channels");
            previous = output[0];
        }

        auto cleanBass = flat;
        cleanBass[index(Param::ampGain)] = 44.0f;
        auto driveBass = cleanBass;
        driveBass[index(Param::ampDriveBlend)] = 100.0f;
        const auto lowB = measure(BassAmplifier {}, cleanBass, rate, 30.87f, 0.035f);
        const auto lowE = measure(BassAmplifier {}, cleanBass, rate, 41.20f, 0.035f);
        expect(lowB > 0.74 * measure(BassAmplifier {}, cleanBass, rate, 110.0f, 0.035f),
               "Trestle lost the low-B fundamental");
        expect(measure(BassAmplifier {}, driveBass, rate, 30.87f, 0.035f) > 0.93 * lowB
               && measure(BassAmplifier {}, driveBass, rate, 41.20f, 0.035f) > 0.90 * lowE
               && thirdHarmonic(BassAmplifier {}, driveBass, 44.0f, 0.38f)
                    > 2.0 * thirdHarmonic(BassAmplifier {}, cleanBass, 44.0f, 0.38f),
               "Trestle Drive Blend did not retain low notes and add upper harmonics");

        auto deepBass = cleanBass;
        deepBass[index(Param::ampDeep)] = 1.0f;
        const auto deepLift = [&](float frequency)
        {
            return measure(BassAmplifier {}, deepBass, rate, frequency, 0.035f)
                 / measure(BassAmplifier {}, cleanBass, rate, frequency, 0.035f);
        };
        expect(std::abs(deepLift(47.0f) - 1.56) < 0.02 && deepLift(550.0f) < 1.02,
               "Trestle Deep did not reinforce the bass range selectively");

        BassAmplifier trestle;
        trestle.prepare(rate);
        trestle.configure(cleanBass, true);
        previous = 0.0f;
        for (unsigned i = 0; i < frames(0.12); ++i)
        {
            if (i % 619 == 0)
                trestle.configure(i % 1238 == 0 ? driveBass : deepBass, false);
            const auto output = trestle.process({ 0.08f * tone(i), 0.0f });
            expect(std::abs(output[0] - previous) < 0.045f && output[1] == 0.0f,
                   "Trestle voicing automation caused a discontinuity or leaked across channels");
            previous = output[0];
        }
    }
}

void tweedAmplifier()
{
    using namespace cyfrin;
    auto settings = defaults();
    settings[index(Param::ampGain)] = 70.0f;
    settings[index(Param::ampMaster)] = -3.0f;
    settings[index(Param::ampSag)] = 20.0f;
    for (const auto rate : { 44100u, 48000u, 96000u })
    {
        const auto measure = [&](float amount, float bias)
        {
            TweedAmplifier amp;
            amp.prepare(rate);
            settings[index(Param::ampBias)] = bias;
            amp.configure(settings, true);
            std::array<std::complex<double>, 3> sums {};
            const auto window = rate / 2;
            for (unsigned i = 0; i < window + rate / 4; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * 220.0 * i / rate;
                const auto sample = amp.process({ amount * static_cast<float>(std::sin(phase)), 0.0f });
                expect(std::abs(sample[0]) <= 1.0f && sample[1] == 0.0f,
                       "Fieldnote produced a non-finite output or leaked between channels");
                if (i < rate / 4)
                    continue;
                for (std::size_t h = 0; h < sums.size(); ++h)
                    sums[h] += static_cast<double>(sample[0]) * std::polar(1.0, -(static_cast<double>(h) + 1.0) * phase);
            }
            std::array<double, 3> levels {};
            std::transform(sums.begin(), sums.end(), levels.begin(),
                           [window](auto value) { return 2.0 * std::abs(value) / window; });
            return levels;
        };

        const auto neutral = measure(0.24f, 50.0f);
        const auto offset = measure(0.24f, 100.0f);
        const auto quiet = measure(0.05f, 50.0f);
        expect(neutral[0] > 0.15 && neutral[2] > quiet[2] * 30.0,
               "Fieldnote's breakup did not respond to playing level");
        expect(neutral[1] < 0.00001 && offset[1] > 0.004 && std::abs(offset[0] / neutral[0] - 1.0) < 0.22,
               "Fieldnote Bias did not add controlled even-harmonic asymmetry");
    }
}

void modernGainAmplifier()
{
    using namespace cyfrin;
    auto flat = defaults();
    for (const auto parameter : { Param::ampGain, Param::ampBass, Param::ampMiddle, Param::ampTreble, Param::ampPresence,
                                  Param::ampSag, Param::ampMaster, Param::ampResonance, Param::ampTight })
        flat[index(parameter)] = 0.0f;
    flat[index(Param::ampMaster)] = -8.0f;
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
    {
        const auto measure = [rate](const Values& settings, float frequency, float amplitude)
        {
            ModernGainAmplifier amp;
            amp.prepare(rate);
            amp.configure(settings, true);
            const auto frames = static_cast<unsigned>(rate / 5);
            double energy = 0.0;
            for (unsigned i = 0; i < frames; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = amp.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(std::isfinite(output[0]) && output[1] == 0.0f,
                       "Ironwake produced nonfinite audio or leaked between channels");
                if (i >= frames / 2)
                    energy += output[0] * output[0];
            }
            return std::sqrt(energy / (frames / 2));
        };

        auto shaped = flat;
        shaped[index(Param::ampTight)] = 1.0f;
        expect(measure(shaped, 82.0f, 0.02f) < measure(flat, 82.0f, 0.02f) * 0.66
               && measure(shaped, 2400.0f, 0.02f) > measure(flat, 2400.0f, 0.02f) * 0.97,
               "Ironwake Tight did not selectively cut the input bass");
        shaped = flat;
        shaped[index(Param::ampResonance)] = 9.0f;
        expect(measure(shaped, 107.0f, 0.02f) > measure(flat, 107.0f, 0.02f) * 2.4
               && measure(shaped, 4300.0f, 0.02f) < measure(flat, 4300.0f, 0.02f) * 1.06,
               "Ironwake Resonance did not selectively reinforce the bass");

        shaped = flat;
        shaped[index(Param::ampGain)] = 78.0f;
        const auto quiet = measure(shaped, 440.0f, 0.015f);
        const auto loud = measure(shaped, 440.0f, 0.24f);
        expect(quiet > measure(flat, 440.0f, 0.015f) * 8.0 && loud > quiet && loud < quiet * 3.5,
               "Ironwake did not deliver both high gain and deliberate compression");
        shaped[index(Param::ampSag)] = 100.0f;
        expect(measure(shaped, 440.0f, 0.24f) < loud * 0.75, "Ironwake Sag did not affect sustained notes");

        ModernGainAmplifier amp;
        amp.prepare(rate);
        amp.configure(shaped, true);
        float previous = 0.0f;
        for (unsigned i = 0; i < static_cast<unsigned>(rate / 7); ++i)
        {
            if (i % 733 == 0)
            {
                shaped[index(Param::ampTight)] = 1.0f - shaped[index(Param::ampTight)];
                shaped[index(Param::ampResonance)] = shaped[index(Param::ampTight)] * 9.0f;
                amp.configure(shaped, false);
            }
            const auto phase = 2.0 * std::numbers::pi * 82.0 * i / rate;
            const auto output = amp.process({ 0.21f * static_cast<float>(std::sin(phase)), 0.0f });
            expect(std::abs(output[0] - previous) < 0.09f, "Ironwake voicing automation produced a discontinuity");
            previous = output[0];
        }
    }
}

void effectPresetFiles()
{
    using cyfrin::Effect;
    using cyfrin::Param;
    const auto defaults = cyfrin::defaults();
    for (std::size_t i = 0; i < cyfrin::effectCount; ++i)
    {
        const auto effect = static_cast<Effect>(i);
        const auto ids = cyfrin::effectPresetParameters(effect);
        cyfrin::EffectPreset preset { effect };
        for (std::size_t j = 0; j < ids.size(); ++j)
            preset.settings[j] = defaults[cyfrin::index(ids[j])];
        const auto data = cyfrin::encodeEffectPreset(preset);
        const auto restored = cyfrin::decodeEffectPreset(data);
        expect(restored && restored->effect == effect && restored->settings == preset.settings,
               "A module preset lost settings during round-trip");
        expect(data.find(cyfrin::parameters[cyfrin::index(cyfrin::effectSwitches[i])].id) == std::string::npos,
               "An effect preset captured the module bypass state");
    }
    const auto amp = cyfrin::effectPresetParameters(Effect::amp);
    expect(std::find(amp.begin(), amp.end(), Param::namOutput) != amp.end(), "Amp preset omitted the capture trim");
    const auto positionOf = [amp](Param parameter)
    {
        const auto found = std::ranges::find(amp, parameter);
        expect(found != amp.end(), "Amp preset omitted its model or controls");
        return static_cast<std::size_t>(found - amp.begin());
    };
    const auto model = positionOf(Param::ampModel);
    cyfrin::EffectPreset ampPreset { Effect::amp };
    for (std::size_t i = 0; i < amp.size(); ++i)
        ampPreset.settings[i] = defaults[cyfrin::index(amp[i])];
    ampPreset.settings[model] = 1.0f;
    const auto emitted = cyfrin::encodeEffectPreset(ampPreset);
    const auto preModel = cyfrin::decodeEffectPreset(emitted.substr(0, emitted.find("amp_model=")));
    const auto harbor = cyfrin::decodeEffectPreset(emitted.substr(0, emitted.find("amp_depth=")));
    expect(preModel && preModel->settings[model] == 0.0f, "Old amp preset did not select Vesper");
    expect(harbor && harbor->settings[model] == 1.0f, "Version 41 amp preset did not retain Harbor");
    ampPreset.settings[model] = 2.0f;
    ampPreset.settings[positionOf(Param::ampBright)] = 0.0f;
    const auto sterlingAmp = cyfrin::encodeEffectPreset(ampPreset);
    const auto oldSterling = cyfrin::decodeEffectPreset(sterlingAmp.substr(0, sterlingAmp.find("amp_bias=")));
    expect(oldSterling && oldSterling->settings == ampPreset.settings, "Version 42 amp preset lost Sterling or its Bright setting");
    ampPreset.settings[model] = 3.0f;
    ampPreset.settings[positionOf(Param::ampBias)] = 70.0f;
    const auto fieldnote = cyfrin::encodeEffectPreset(ampPreset);
    const auto oldFieldnote = cyfrin::decodeEffectPreset(fieldnote.substr(0, fieldnote.find("amp_resonance=")));
    expect(oldFieldnote && oldFieldnote->settings == ampPreset.settings, "Version 43 amp preset lost Fieldnote or its Bias setting");
    ampPreset.settings[model] = 4.0f;
    ampPreset.settings[positionOf(Param::ampResonance)] = 5.3f;
    ampPreset.settings[positionOf(Param::ampTight)] = 1.0f;
    const auto ironwake = cyfrin::encodeEffectPreset(ampPreset);
    const auto modernAmp = cyfrin::decodeEffectPreset(ironwake);
    expect(modernAmp && modernAmp->settings == ampPreset.settings, "New amp preset lost Ironwake or its voicing controls");
    expect(!cyfrin::decodeEffectPreset(ironwake.substr(0, ironwake.find("amp_tight="))),
           "Incomplete Ironwake preset was accepted");
    const auto oldIronwake = cyfrin::decodeEffectPreset(ironwake.substr(0, ironwake.find("amp_cut=")));
    expect(oldIronwake && oldIronwake->settings == ampPreset.settings, "Version 44 amp preset lost Ironwake or its settings");
    ampPreset.settings[model] = 5.0f;
    ampPreset.settings[positionOf(Param::ampCut)] = 29.0f;
    ampPreset.settings[positionOf(Param::ampChime)] = 1.0f;
    const auto crownline = cyfrin::encodeEffectPreset(ampPreset);
    const auto classA = cyfrin::decodeEffectPreset(crownline);
    expect(classA && classA->settings == ampPreset.settings, "New amp preset lost Crownline or its voicing controls");
    expect(!cyfrin::decodeEffectPreset(crownline.substr(0, crownline.find("amp_chime="))),
           "Incomplete Crownline preset was accepted");
    const auto oldCrownline = cyfrin::decodeEffectPreset(crownline.substr(0, crownline.find("amp_channel_mix=")));
    expect(oldCrownline && oldCrownline->settings == ampPreset.settings, "Version 45 amp preset lost Crownline or its settings");
    ampPreset.settings[model] = 6.0f;
    ampPreset.settings[positionOf(Param::ampChannelMix)] = 46.0f;
    ampPreset.settings[positionOf(Param::ampBoost)] = 1.0f;
    const auto rookwell = cyfrin::encodeEffectPreset(ampPreset);
    const auto vintageCrunch = cyfrin::decodeEffectPreset(rookwell);
    expect(vintageCrunch && vintageCrunch->settings == ampPreset.settings, "New amp preset lost Rookwell or its voicing controls");
    expect(!cyfrin::decodeEffectPreset(rookwell.substr(0, rookwell.find("amp_boost="))),
           "Incomplete Rookwell preset was accepted");
    const auto oldRookwell = cyfrin::decodeEffectPreset(rookwell.substr(0, rookwell.find("amp_damping=")));
    expect(oldRookwell && oldRookwell->settings == ampPreset.settings, "Version 46 amp preset lost the Rookwell settings");
    ampPreset.settings[model] = 7.0f;
    ampPreset.settings[positionOf(Param::ampDamping)] = 58.0f;
    ampPreset.settings[positionOf(Param::ampLead)] = 1.0f;
    const auto northwick = cyfrin::encodeEffectPreset(ampPreset);
    const auto classicRock = cyfrin::decodeEffectPreset(northwick);
    expect(classicRock && classicRock->settings == ampPreset.settings, "New amp preset lost Northwick or its voicing controls");
    expect(!cyfrin::decodeEffectPreset(northwick.substr(0, northwick.find("amp_lead="))),
           "Incomplete Northwick preset was accepted");
    const auto oldNorthwick = cyfrin::decodeEffectPreset(northwick.substr(0, northwick.find("amp_focus=")));
    expect(oldNorthwick && oldNorthwick->settings == ampPreset.settings, "Version 47 amp preset lost the Northwick settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::loxley));
    ampPreset.settings[positionOf(Param::ampFocus)] = 48.0f;
    ampPreset.settings[positionOf(Param::ampCascade)] = 1.0f;
    const auto loxley = cyfrin::encodeEffectPreset(ampPreset);
    const auto hotRoddedLead = cyfrin::decodeEffectPreset(loxley);
    expect(hotRoddedLead && hotRoddedLead->settings == ampPreset.settings, "Loxley amp preset lost its voicing controls");
    const auto incompleteLoxley = loxley.substr(0, loxley.find("amp_cascade="));
    expect(!cyfrin::decodeEffectPreset(incompleteLoxley), "Incomplete Loxley preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteLoxley + "amp_cascade=0.5\n"), "Fractional Cascade switch value was accepted");
    const auto oldLoxley = cyfrin::decodeEffectPreset(loxley.substr(0, loxley.find("amp_bloom=")));
    expect(oldLoxley && oldLoxley->settings == ampPreset.settings, "Version 48 amp preset lost the Loxley settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::juniper));
    ampPreset.settings[positionOf(Param::ampBloom)] = 58.0f;
    ampPreset.settings[positionOf(Param::ampFat)] = 1.0f;
    const auto juniper = cyfrin::encodeEffectPreset(ampPreset);
    const auto blues = cyfrin::decodeEffectPreset(juniper);
    expect(blues && blues->settings == ampPreset.settings, "Juniper amp preset lost its voicing controls");
    const auto incompleteJuniper = juniper.substr(0, juniper.find("amp_fat="));
    expect(!cyfrin::decodeEffectPreset(incompleteJuniper), "Incomplete Juniper preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteJuniper + "amp_fat=0.5\n"), "Fractional Fat switch value was accepted");
    const auto oldJuniper = cyfrin::decodeEffectPreset(juniper.substr(0, juniper.find("amp_sustain=")));
    expect(oldJuniper && oldJuniper->settings == ampPreset.settings, "Version 49 amp preset lost the Juniper settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::orison));
    ampPreset.settings[positionOf(Param::ampSustain)] = 56.0f;
    ampPreset.settings[positionOf(Param::ampSilk)] = 1.0f;
    const auto orison = cyfrin::encodeEffectPreset(ampPreset);
    const auto melodicLead = cyfrin::decodeEffectPreset(orison);
    expect(melodicLead && melodicLead->settings == ampPreset.settings, "Orison amp preset lost its voicing controls");
    const auto incompleteOrison = orison.substr(0, orison.find("amp_silk="));
    expect(!cyfrin::decodeEffectPreset(incompleteOrison), "Incomplete Orison preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteOrison + "amp_silk=0.5\n"), "Fractional Silk switch value was accepted");
    const auto oldOrison = cyfrin::decodeEffectPreset(orison.substr(0, orison.find("amp_low_drive=")));
    expect(oldOrison && oldOrison->settings == ampPreset.settings, "Version 50 amp preset lost the Orison settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::strata));
    ampPreset.settings[positionOf(Param::ampLowDrive)] = 28.0f;
    ampPreset.settings[positionOf(Param::ampContour)] = 1.0f;
    const auto strata = cyfrin::encodeEffectPreset(ampPreset);
    const auto progressiveMetal = cyfrin::decodeEffectPreset(strata);
    expect(progressiveMetal && progressiveMetal->settings == ampPreset.settings, "Strata amp preset lost its voicing controls");
    const auto incompleteStrata = strata.substr(0, strata.find("amp_contour="));
    expect(!cyfrin::decodeEffectPreset(incompleteStrata), "Incomplete Strata preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteStrata + "amp_contour=0.5\n"), "Fractional Contour switch value was accepted");
    const auto oldStrata = cyfrin::decodeEffectPreset(strata.substr(0, strata.find("amp_warmth=")));
    expect(oldStrata && oldStrata->settings == ampPreset.settings, "Version 51 amp preset lost the Strata settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::marlow));
    ampPreset.settings[positionOf(Param::ampWarmth)] = 46.0f;
    ampPreset.settings[positionOf(Param::ampPad)] = 1.0f;
    const auto marlow = cyfrin::encodeEffectPreset(ampPreset);
    const auto jazz = cyfrin::decodeEffectPreset(marlow);
    expect(jazz && jazz->settings == ampPreset.settings, "Marlow amp preset lost its voicing controls");
    const auto incompleteMarlow = marlow.substr(0, marlow.find("amp_pad="));
    expect(!cyfrin::decodeEffectPreset(incompleteMarlow), "Incomplete Marlow preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteMarlow + "amp_pad=0.5\n"), "Fractional Pad switch value was accepted");
    const auto oldMarlow = cyfrin::decodeEffectPreset(marlow.substr(0, marlow.find("amp_notch_frequency=")));
    expect(oldMarlow && oldMarlow->settings == ampPreset.settings, "Version 52 amp preset lost the Marlow settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::alder));
    ampPreset.settings[positionOf(Param::ampNotchFrequency)] = 312.0f;
    ampPreset.settings[positionOf(Param::ampNotch)] = 1.0f;
    const auto alder = cyfrin::encodeEffectPreset(ampPreset);
    const auto acoustic = cyfrin::decodeEffectPreset(alder);
    expect(acoustic && acoustic->settings == ampPreset.settings, "Alder preamp preset lost its notch controls");
    const auto incompleteAlder = alder.substr(0, alder.find("amp_notch="));
    expect(!cyfrin::decodeEffectPreset(incompleteAlder), "Incomplete Alder preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteAlder + "amp_notch=0.5\n"), "Fractional Notch switch value was accepted");
    const auto oldAlder = cyfrin::decodeEffectPreset(alder.substr(0, alder.find("amp_drive_blend=")));
    expect(oldAlder && oldAlder->settings == ampPreset.settings, "Version 53 amp preset lost the Alder settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::trestle));
    ampPreset.settings[positionOf(Param::ampDriveBlend)] = 34.0f;
    ampPreset.settings[positionOf(Param::ampDeep)] = 1.0f;
    const auto trestle = cyfrin::encodeEffectPreset(ampPreset);
    const auto bassAmp = cyfrin::decodeEffectPreset(trestle);
    expect(bassAmp && bassAmp->settings == ampPreset.settings, "Trestle amp preset lost its voicing controls");
    const auto incompleteTrestle = trestle.substr(0, trestle.find("amp_deep="));
    expect(!cyfrin::decodeEffectPreset(incompleteTrestle), "Incomplete Trestle preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteTrestle + "amp_deep=0.5\n"), "Fractional Deep switch value was accepted");
    const auto delay = cyfrin::effectPresetParameters(Effect::delay);
    expect(std::find(delay.begin(), delay.end(), Param::delayDivision) != delay.end(),
           "Delay preset omitted the tempo division");
    const auto bbd = cyfrin::effectPresetParameters(Effect::bucketBrigade);
    expect(std::find(bbd.begin(), bbd.end(), Param::bbdSync) != bbd.end()
           && std::find(bbd.begin(), bbd.end(), Param::bbdDivision) != bbd.end(),
           "Bucket-brigade preset omitted its tempo settings");
    const auto tape = cyfrin::effectPresetParameters(Effect::tapeEcho);
    expect(tape.size() == 8 && tape.back() == Param::tapeDivision, "Tape preset omitted a control or its beat length");

    constexpr std::string_view cabinet = "CyfrinEffect 1\ncabinet\ncab_low_cut=64\ncab_high_cut=7400\n";
    const auto singleMic = cyfrin::decodeEffectPreset(cabinet);
    const auto pairText = std::string(cabinet) + "cab_mic_blend=27\n";
    const auto pair = cyfrin::decodeEffectPreset(pairText);
    const auto inverted = cyfrin::decodeEffectPreset(pairText + "cab_mic_invert=1\n");
    const auto alignment = cyfrin::decodeEffectPreset(pairText + "cab_mic_invert=1\ncab_mic_delay=-2.125\n");
    expect(singleMic && pair && inverted && singleMic->settings[2] == 50.0f && pair->settings[2] == 27.0f
           && pair->settings[3] == 0.0f && inverted->settings[3] == 1.0f,
           "Cabinet presets failed to restore blend or migrate the earlier format");
    expect(!cyfrin::decodeEffectPreset(pairText + "cab_mic_invert=0.5\n"), "Cabinet preset accepted a fractional polarity toggle");
    expect(inverted && alignment && inverted->settings[4] == 0.0f && alignment->settings[4] == -2.125f
           && !cyfrin::decodeEffectPreset(pairText + "cab_mic_delay=-5.001\n"),
           "Cabinet presets failed to migrate or validate the mic delay");
    const auto trimmed = cyfrin::decodeEffectPreset(pairText + "cab_level=-7.25\n");
    expect(alignment && alignment->settings[5] == 0.0f && trimmed && trimmed->settings[5] == -7.25f
           && !cyfrin::decodeEffectPreset(pairText + "cab_level=12.01\n"),
           "Cabinet presets failed to migrate or validate the output level");
    const auto panned = cyfrin::decodeEffectPreset(pairText + "cab_pan=-75\n");
    expect(trimmed && trimmed->settings[6] == 0.0f && panned && panned->settings[6] == -75.0f
           && !cyfrin::decodeEffectPreset(pairText + "cab_pan=101\n"),
           "Cabinet presets failed to migrate or validate stereo pan");

    constexpr std::string_view ember = "CyfrinEffect 1\r\ndrive\r\ndrive_tone=25\r\ndrive_level=-1.3\r\ndrive_gain=62";
    const auto imported = cyfrin::decodeEffectPreset(ember);
    expect(imported && imported->settings[0] == 62.0f && imported->settings[1] == 25.0f,
           "Windows line endings or reordered settings failed to load");
    for (const auto invalid : {
        "CyfrinEffect 2\ndrive\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\nunknown\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_gain=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\namp_master=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=nan\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=101\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36x\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\noutput=-3\n",
        "CyfrinEffect 1\nvibe\nvibe_rate=1.6\nvibe_depth=72\nvibe_width=35\nvibe_mode=0.5\n",
        "CyfrinEffect 1\nbucket_brigade\nbbd_time=310\nbbd_feedback=33\nbbd_modulation=18\nbbd_mix=30\nbbd_sync=1\nbbd_division=1.5\n",
        "CyfrinEffect 1\nping_pong\nping_pong_time=365\nping_pong_feedback=52\nping_pong_start=0.5\n"
        "ping_pong_mix=32\nping_pong_sync=0\nping_pong_division=0\n" })
        expect(!cyfrin::decodeEffectPreset(invalid), "Invalid module preset was accepted");
    expect(!cyfrin::decodeEffectPreset(std::string(cyfrin::effectPresetByteLimit + 1, 'x')),
           "Oversized effect preset was accepted");
}
} // namespace

int main()
{
    try
    {
        convolver();
        bypassAndMeters();
        delayTiming();
        bucketBrigadeDsp();
        bucketBrigadeRack();
        tapeEchoDsp();
        tapeEchoRack();
        pingPongDsp();
        pingPongRack();
        reverseDelayDsp();
        reverseDelayRack();
        multiTapDelayDsp();
        duckingDelayDsp();
        modulatedDelayDsp();
        shimmerDelayDsp();
        roomReverbDsp();
        plateReverbDsp();
        springReverbDsp();
        chamberReverbDsp();
        cathedralReverbDsp();
        ambientReverbDsp();
        shimmerReverbDsp();
        reverseReverbDsp();
        convolutionReverbDsp();
        wahDsp();
        autoWahDsp();
        envelopeFilterDsp();
        resonantFilterDsp();
        acousticSimulatorDsp();
        transparentOverdriveDsp();
        bluesOverdriveDsp();
        midBoostOverdriveDsp();
        britishDistortionDsp();
        hardClipDistortionDsp();
        modernDistortionDsp();
        metalDistortionDsp();
        siliconFuzzDsp();
        germaniumFuzzDsp();
        octaveFuzzDsp();
        tubeSaturationDsp();
        tapeSaturationDsp();
        cleanCrunchDriveDsp();
        opticalCompressorDsp();
        fetCompressorDsp();
        guitarSustainerDsp();
        noiseSuppressorDsp();
        volumePedalDsp();
        expanderDsp();
        limiterDsp();
        convolutionReverbReplacement();
        graphicEqualizerDsp<cyfrin::GraphicEqualizer>();
        graphicEqualizerDsp<cyfrin::TenBandEqualizer>();
        parametricEqResponse();
        passFilterDsp<cyfrin::PassBand::high, cyfrin::HighPassFilter>(cyfrin::Param::highPassCutoff,
                                                                  cyfrin::Param::highPassSlope);
        passFilterDsp<cyfrin::PassBand::low, cyfrin::LowPassFilter>(cyfrin::Param::lowPassCutoff,
                                                                cyfrin::Param::lowPassSlope);
        tenBandSampleRateChange();
        delayHistoryReset();
        spillover();
        chorusDsp();
        flangerDsp();
        phaserDsp();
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
        referenceRigs();
        for (const auto& studio : cyfrin::studioPresets())
        {
            for (const auto effect : { cyfrin::Param::gateOn, cyfrin::Param::compOn, cyfrin::Param::eqOn,
                                       cyfrin::Param::delayOn, cyfrin::Param::reverbOn, cyfrin::Param::chorusOn,
                                       cyfrin::Param::flangerOn, cyfrin::Param::phaserOn, cyfrin::Param::tremoloOn,
                                       cyfrin::Param::harmonicTremoloOn, cyfrin::Param::vibratoOn,
                                       cyfrin::Param::rotaryOn, cyfrin::Param::vibeOn, cyfrin::Param::autoPanOn,
                                       cyfrin::Param::bbdOn, cyfrin::Param::tapeOn, cyfrin::Param::pingPongOn,
                                       cyfrin::Param::reverseOn, cyfrin::Param::multiTapOn, cyfrin::Param::duckingOn,
                                       cyfrin::Param::modDelayOn, cyfrin::Param::shimmerOn, cyfrin::Param::roomOn,
                                       cyfrin::Param::plateOn, cyfrin::Param::springOn, cyfrin::Param::chamberOn,
                                       cyfrin::Param::cathedralOn, cyfrin::Param::ambientOn, cyfrin::Param::shimmerReverbOn,
                                       cyfrin::Param::reverseReverbOn, cyfrin::Param::convolutionReverbOn,
                                       cyfrin::Param::graphicEqOn, cyfrin::Param::tenBandEqOn, cyfrin::Param::highPassOn,
                                       cyfrin::Param::lowPassOn, cyfrin::Param::wahOn, cyfrin::Param::autoWahOn,
                                       cyfrin::Param::envelopeFilterOn, cyfrin::Param::resonantFilterOn,
                                       cyfrin::Param::acousticSimulatorOn, cyfrin::Param::transparentOn, cyfrin::Param::bluesOn,
                                       cyfrin::Param::midBoostOn, cyfrin::Param::britishOn, cyfrin::Param::hardClipOn,
                                       cyfrin::Param::modernOn, cyfrin::Param::metalOn, cyfrin::Param::siliconFuzzOn,
                                       cyfrin::Param::germaniumFuzzOn, cyfrin::Param::octaveFuzzOn,
                                       cyfrin::Param::tubeSaturationOn,
                                       cyfrin::Param::tapeSaturationOn, cyfrin::Param::cleanCrunchOn,
                                       cyfrin::Param::optoOn, cyfrin::Param::fetOn, cyfrin::Param::sustainOn,
                                       cyfrin::Param::volumePedalOn, cyfrin::Param::expanderOn, cyfrin::Param::limiterOn })
                expect(studio.values[cyfrin::index(effect)] == 0, "Focused preset enabled an effect outside the studio");
            expect(studio.values[cyfrin::index(cyfrin::Param::ampOn)] == 1, "Focused preset bypassed the amplifier");
        }
        waveRoundTrip();
        cabinetSwap();
        modeledCabinets();
        cabinetMicrophonePositions();
        cabinetMicrophoneBlend();
        cabinetPolarityTransition();
        cabinetMicAlignment();
        cabinetOutputLevel();
        cabinetStereoPan();
        cabinetConvolutionModeAudio();
        neuralCapture();
        neuralLibraryMetadata();
        neuralCalibration();
        neuralCabinetBypass();
        serialRoutingHistory();
        serialRoutingMembership();
        serialRoutingAudio();
        independentPedalSlots();
        parallelRoutingHistory();
        parallelRoutingAudio();
        dualRigSnapshots();
        dualRigAudio();
        vintageCleanAmplifier();
        ampVoicingControls();
        tweedAmplifier();
        modernGainAmplifier();
        effectPresetFiles();
        auto invalid = cyfrin::serialOrder;
        invalid[0] = invalid[1];
        expect(!cyfrin::isValid(invalid) && cyfrin::isValid(cyfrin::serialOrder), "Order validation failed");
        const auto dry = cyfrin::recommendTone("warm clean no delay dry");
        expect(dry[cyfrin::index(cyfrin::Param::delayOn)] == 0 && dry[cyfrin::index(cyfrin::Param::reverbOn)] == 0,
               "Tone generation ignored dry request");
        std::cout << "DSP, WAV, order and cabinet integration tests passed\n";
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
