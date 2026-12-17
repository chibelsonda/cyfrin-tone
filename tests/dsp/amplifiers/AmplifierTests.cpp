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

/// Exercise amp voicing, small-signal calibration, stereo isolation and automation at each device rate.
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

        // At 12% Gain the linear preamp gain is 0.9432. Allow 2% for passband losses at 440 Hz.
        const auto alderGain = measure(AcousticPreamplifier {}, flat, rate, 440.0f, 0.01f) * std::sqrt(2.0) / 0.01;
        expect(std::abs(alderGain / (0.9432 * dbToGain(-2.0f)) - 1.0) < 0.02,
               "Alder small-signal output calibration changed");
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
} // namespace

void runAmplifierTests()
{
    vintageCleanAmplifier();
    ampVoicingControls();
    tweedAmplifier();
    modernGainAmplifier();
}
} // namespace cyfrin::test
