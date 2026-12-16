#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "features/cabinets/CabinetGeometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

namespace cyfrin::test
{
namespace
{
/// Verify fine geometry affects both close and room responses and enforces the modeled bounds.
void cabinetFinePlacement()
{
    constexpr CabinetMicAdjustment movement { 33, 54, 19 };
    constexpr std::array closeMics { CabinetMicrophone::coilD1, CabinetMicrophone::weftR1, CabinetMicrophone::folioC1 };
    const auto difference = [](std::span<const float> a, std::span<const float> b)
    {
        expect(a.size() == b.size(), "Fine microphone placement changed the response length");
        double sum = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            expect(std::isfinite(b[i]), "Fine microphone geometry produced a non-finite sample");
            sum += std::abs(a[i] - b[i]);
        }
        return sum;
    };
    for (const auto& info : cabinetModels)
    {
        for (const auto rate : { 48000.0, 192000.0 })
        {
            for (const auto mic : closeMics)
            {
                const auto stock = cabinetImpulse(rate, info.model, mic);
                const auto adjusted = cabinetImpulse(rate, info.model, mic, movement);
                expect(difference(stock, adjusted) > 0.01, "Fine placement did not change a close microphone response");
                expect(cabinetImpulse(rate, info.model, mic, { 101, 0, 0 }) == stock,
                       "An out-of-range adjustment was applied");
            }
            const auto oldRoom = cabinetImpulse(rate, info.model, CabinetMicrophone::room41);
            const auto movedRoom = cabinetImpulse(rate, info.model, CabinetMicrophone::room41, { 30, 220, 0 });
            expect(difference(oldRoom, movedRoom) > 0.01, "Fine placement did not change the room microphone response");
        }
    }

    constexpr auto single = CabinetModel::bramble;
    constexpr auto mic = CabinetMicrophone::coilD1OnAxis;
    const auto straight = cabinetImpulse(48000, single, mic);
    const auto turned = cabinetImpulse(48000, single, mic, { 0, 0, 35 });
    expect(*std::ranges::max_element(turned) < 0.95f * *std::ranges::max_element(straight),
           "Single-driver cabinet normalization erased the microphone's off-axis pickup loss");
    expect(decodeCabinetMicAdjustment(encodeCabinetMicAdjustment(movement), single, mic) == movement
           && !decodeCabinetMicAdjustment("33,54,19,0", single, mic)
           && !decodeCabinetMicAdjustment("33,54,19", single, CabinetMicrophone::factory)
           && !decodeCabinetMicAdjustment("0,0,1", single, CabinetMicrophone::room41),
           "Precise microphone offsets did not round-trip or accepted invalid geometry");

    constexpr CabinetVoicing pair { single, mic, mic, movement, { -19, 32, -14 } };
    for (const auto target : { CabinetMic::first, CabinetMic::second })
    {
        const auto first = target == CabinetMic::first;
        auto prepared = Engine::prepareCabinet(48000, {}, pair);
        const auto impulse = cabinetImpulse(48000, pair.model, mic, first ? pair.primaryAdjustment : pair.secondaryAdjustment);
        auto reference = Engine::prepareCabinet(48000, impulse);
        auto controls = defaults();
        controls[index(Param::cabMicBlend)] = first ? 0.0f : 100.0f;
        prepared->configure(controls, true);
        reference->configure(controls, true);
        for (std::size_t frame = 0; frame < 3000; ++frame)
        {
            const Stereo input { frame == 0 ? 0.5f : 0.0f, 0.0f };
            expect(prepared->process(input) == reference->process(input),
                   "The cabinet asset builder ignored an adjusted microphone path");
        }
    }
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
} // namespace

void runMicrophoneTests()
{
    cabinetFinePlacement();
    cabinetMicrophonePositions();
    cabinetMicrophoneBlend();
    cabinetPolarityTransition();
    cabinetMicAlignment();
    cabinetOutputLevel();
    cabinetStereoPan();
}
} // namespace cyfrin::test
