#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/serialization/Wave.h"
#include "core/dsp/Convolver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cyfrin::test
{
namespace
{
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

void studioPresetsStayFocused()
{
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
                                   cyfrin::Param::volumePedalOn, cyfrin::Param::expanderOn, cyfrin::Param::limiterOn,
                                   cyfrin::Param::cleanBoostOn, cyfrin::Param::analogChorusOn,
                                   cyfrin::Param::dimensionChorusOn, cyfrin::Param::throughZeroFlangerOn,
                                   cyfrin::Param::multiStagePhaserOn, cyfrin::Param::digitalDelayOn,
                                   cyfrin::Param::toneStackEqOn, cyfrin::Param::octaverOn,
                                   cyfrin::Param::pitchShiftOn, cyfrin::Param::detuneOn, cyfrin::Param::harmonyOn })
            expect(studio.values[cyfrin::index(effect)] == 0, "Focused preset enabled an effect outside the studio");
        expect(studio.values[cyfrin::index(cyfrin::Param::ampOn)] == 1, "Focused preset bypassed the amplifier");
    }
}

void engineDefaultsAndOrder()
{
    auto invalid = cyfrin::serialOrder;
    invalid[0] = invalid[1];
    expect(!cyfrin::isValid(invalid) && cyfrin::isValid(cyfrin::serialOrder), "Order validation failed");
    const auto dry = cyfrin::recommendTone("warm clean no delay dry");
    expect(dry[cyfrin::index(cyfrin::Param::delayOn)] == 0 && dry[cyfrin::index(cyfrin::Param::reverbOn)] == 0,
           "Tone generation ignored dry request");
}
} // namespace

void runEngineTests()
{
    convolver();
    bypassAndMeters();
    referenceRigs();
    waveRoundTrip();
    studioPresetsStayFocused();
    engineDefaultsAndOrder();
}
} // namespace cyfrin::test
