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
#include <iostream>
#include <limits>
#include <numbers>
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
    expect(SignalRouting::decodeMembership(std::to_string(chain.included), supported) == chain.included
           && !SignalRouting::decodeMembership(std::to_string(chain.included), slotMaskFor(autoPanSlotCount))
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
    const auto membership = std::to_string(chain.included);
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
    const auto membership = std::to_string(chain.included);
    expect(SignalRouting::decodeMembership(membership, allSlots) == chain.included
           && !SignalRouting::decodeMembership(membership, slotMaskFor(tapeEchoSlotCount))
           && SignalRouting::decodeMembership("1099511627775", allSlots) == allSlots
           && !SignalRouting::decodeMembership("1099511627776", allSlots), "The rack membership lost a ping-pong slot");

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
    const auto membership = std::to_string(chain.included);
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
    const auto membership = std::to_string(chain.included);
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
    const auto modules = std::to_string(chain.included | studioEffects);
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
void neuralCapture()
{
    if (!cyfrin::NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-neural-test.nam";
    {
        std::ofstream model(path);
        model << R"({"version":"0.5.4","architecture":"LSTM","sample_rate":48000,
            "config":{"input_size":1,"hidden_size":1,"num_layers":1},
            "weights":[0,0,0,0,2,0,0,0,2,-2,0,2,0,0,1,0]})";
    }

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

void serialRoutingHistory()
{
    using cyfrin::Effect;
    using cyfrin::Slot;
    const cyfrin::Order original { Effect::gate, Effect::drive, Effect::compressor, Effect::amp,
                                   Effect::delay, Effect::cabinet, Effect::equalizer, Effect::reverb, Effect::chorus,
                                   Effect::flanger, Effect::phaser, Effect::tremolo, Effect::harmonicTremolo,
                                   Effect::vibrato, Effect::rotary, Effect::vibe, Effect::autoPan,
                                   Effect::bucketBrigade, Effect::tapeEcho, Effect::pingPong };
    const cyfrin::Order moved { Effect::gate, Effect::amp, Effect::compressor, Effect::cabinet,
                                Effect::delay, Effect::drive, Effect::equalizer, Effect::reverb, Effect::chorus,
                                Effect::flanger, Effect::phaser, Effect::tremolo, Effect::harmonicTremolo,
                                Effect::vibrato, Effect::rotary, Effect::vibe, Effect::autoPan,
                                Effect::bucketBrigade, Effect::tapeEcho, Effect::pingPong };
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
    expect(SignalRouting::decodeRack(encoded) == defaultRackOrder && encoded.ends_with("yzABCD"),
           "Expanded rack encoding did not preserve the ping-pong delay slots");
    expect(SignalRouting::decodeRack(encoded.substr(0, chorusSlotCount), chorusSlotCount) == defaultRackOrder,
           "Version 6 rack order did not migrate with the flanger slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, flangerSlotCount), flangerSlotCount) == defaultRackOrder,
           "Version 7 rack order did not migrate with the phaser slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, phaserSlotCount), phaserSlotCount) == defaultRackOrder,
           "Version 8 rack order did not migrate with the tremolo slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, tremoloSlotCount), tremoloSlotCount) == defaultRackOrder,
           "Version 9 rack order did not migrate with the harmonic tremolo slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, harmonicTremoloSlotCount), harmonicTremoloSlotCount) == defaultRackOrder,
           "Version 10 rack order did not migrate with the vibrato slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, vibratoSlotCount), vibratoSlotCount) == defaultRackOrder,
           "Version 11 rack order did not migrate with the rotary slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, rotarySlotCount), rotarySlotCount) == defaultRackOrder,
           "Version 12 rack order did not migrate with the optical vibe slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, vibeSlotCount), vibeSlotCount) == defaultRackOrder,
           "Version 13 rack order did not migrate with the auto-pan slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, autoPanSlotCount), autoPanSlotCount) == defaultRackOrder,
           "Version 14 rack order did not migrate with the bucket-brigade delay slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, bucketBrigadeSlotCount), bucketBrigadeSlotCount) == defaultRackOrder,
           "Version 15 rack order did not migrate with the tape echo slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, tapeEchoSlotCount), tapeEchoSlotCount) == defaultRackOrder,
           "Version 16 rack order did not migrate with the ping-pong delay slots appended");
    constexpr auto olderOrder = 0xDCBA9876543210ull;
    expect(SignalRouting::decodeLegacyRack(olderOrder, pedalCopySlotCount) == defaultRackOrder &&
           SignalRouting::decodeLegacyRack(0xFEDCBA9876543210ull, dualRigSlotCount) == defaultRackOrder &&
           ParallelSection::decode(0x221, 4) == ParallelSection { 1, 2, 2 } &&
           ParallelSection::decode(0x841, 5) == ParallelSection { 1, 2, 2 } &&
           ParallelSection::decode(ParallelSection{ 0, slotCount, 0 }.encode()) == ParallelSection { 0, slotCount, 0 },
           "Legacy topology migration or the full-width branch encoding failed");
    expect(!SignalRouting::decodeRack(encoded.substr(0, slotCount - 1)) &&
           !SignalRouting::decodeRack(encoded.substr(0, slotCount - 1) + encoded.front()) &&
           !SignalRouting::decodeRack(encoded.substr(0, slotCount - 1) + '-') &&
           !SignalRouting::decodeRack("0123456789abcdefgi", chorusSlotCount), "Invalid expanded routes were accepted");
}

void dualRigAudio()
{
    using namespace cyfrin;
    constexpr RackOrder order { Slot::amp, Slot::cabinet, Slot::amp2, Slot::cabinet2,
        Slot::gate, Slot::compressor, Slot::drive, Slot::equalizer, Slot::delay, Slot::reverb,
        Slot::gate2, Slot::compressor2, Slot::drive2, Slot::equalizer2, Slot::delay2, Slot::reverb2,
        Slot::chorus, Slot::chorus2, Slot::flanger, Slot::flanger2, Slot::phaser, Slot::phaser2, Slot::tremolo, Slot::tremolo2,
        Slot::harmonicTremolo, Slot::harmonicTremolo2, Slot::vibrato, Slot::vibrato2, Slot::rotary, Slot::rotary2,
        Slot::vibe, Slot::vibe2, Slot::autoPan, Slot::autoPan2, Slot::bucketBrigade, Slot::bucketBrigade2,
        Slot::tapeEcho, Slot::tapeEcho2, Slot::pingPong, Slot::pingPong2 };
    const RackChain chain { order, slotBit(Slot::amp) | slotBit(Slot::cabinet) | slotBit(Slot::amp2) | slotBit(Slot::cabinet2),
                            { 0, 2, 2 } };
    expect(chain.valid(), "Dual-rig fixture did not create two complete branches");

    const std::array primaryIr { 0.80f, 0.0f, -0.15f };
    const std::array secondIr { 0.40f, 0.20f, 0.13f, 0.0f, 0.1f };
    auto primary = defaults();
    primary[index(Param::output)] = 0;
    primary[index(Param::ampGain)] = 15;
    primary[index(Param::ampMaster)] = -4;
    auto second = primary;
    second[index(Param::ampGain)] = 88;
    second[index(Param::cabLowCut)] = 184;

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
    const auto dual = [&](float b, bool replaceSecond)
    {
        Engine engine;
        Engine::RigAssets assets;
        assets.cabinets[0] = Engine::prepareCabinet(48000, primaryIr);
        assets.cabinets[1] = Engine::prepareCabinet(48000, replaceSecond ? std::span<const float>(primaryIr)
                                                                       : std::span<const float>(secondIr));
        engine.prepareRig(48000, std::move(assets));
        auto a = primary;
        a[index(Param::branchBlend)] = b;
        const auto render = [&](Block& buffer)
        {
            engine.processRack(buffer.data(), nullptr, buffer.size(), chain.renderValues(a),
                               chain.renderValues(second, true), order, 120, false, chain.renderSection());
        };
        if (replaceSecond)
        {
            engine.publishCabinet(Engine::prepareCabinet(48000, secondIr), Slot::cabinet2);
            Block silence {};
            render(silence);
        }
        auto audio = input;
        render(audio);
        return audio;
    };

    const auto a = dual(0, false);
    const auto b = dual(100, false);
    const auto mixed = dual(50, false);
    const auto swapped = dual(100, true);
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
        difference += std::abs(a[i] - b[i]);
    }
    expect(difference > 1.0f, "Distinct amp and cabinet settings produced indistinguishable branches");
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
    const auto delay = cyfrin::effectPresetParameters(Effect::delay);
    expect(std::find(delay.begin(), delay.end(), Param::delayDivision) != delay.end(),
           "Delay preset omitted the tempo division");
    const auto bbd = cyfrin::effectPresetParameters(Effect::bucketBrigade);
    expect(std::find(bbd.begin(), bbd.end(), Param::bbdSync) != bbd.end()
           && std::find(bbd.begin(), bbd.end(), Param::bbdDivision) != bbd.end(),
           "Bucket-brigade preset omitted its tempo settings");
    const auto tape = cyfrin::effectPresetParameters(Effect::tapeEcho);
    expect(tape.size() == 8 && tape.back() == Param::tapeDivision, "Tape preset omitted a control or its beat length");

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
                                       cyfrin::Param::bbdOn, cyfrin::Param::tapeOn, cyfrin::Param::pingPongOn })
                expect(studio.values[cyfrin::index(effect)] == 0, "Focused preset enabled an effect outside the studio");
            expect(studio.values[cyfrin::index(cyfrin::Param::ampOn)] == 1, "Focused preset bypassed the amplifier");
        }
        waveRoundTrip();
        cabinetSwap();
        neuralCapture();
        serialRoutingHistory();
        serialRoutingMembership();
        serialRoutingAudio();
        independentPedalSlots();
        parallelRoutingHistory();
        parallelRoutingAudio();
        dualRigSnapshots();
        dualRigAudio();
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
