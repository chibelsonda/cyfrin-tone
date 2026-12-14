#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/audio/Tempo.h"
#include "core/graph/SignalRouting.h"
#include "features/presets/EffectPreset.h"

#include <numbers>

namespace cyfrin::test
{
namespace
{
constexpr float rate = 48000.0f;

float sine(unsigned i, float pitch = 220.0f)
{
    return std::sin(2.0f * std::numbers::pi_v<float> * pitch * static_cast<float>(i) / rate);
}

template<class Sample>
void runFrames(double seconds, Sample sample)
{
    for (unsigned i = 0; i < static_cast<unsigned>(seconds * rate); ++i)
        sample(i);
}

void gateTiming()
{
    GateHold hold;
    expect(!hold.update(false, false, 3), "Hysteresis opened a closed gate below the opening threshold");
    expect(hold.update(true, false, 3), "Gate did not open above the threshold");
    expect(hold.update(false, false, 3), "Gate closed inside its hysteresis band");
    for (int i = 0; i < 3; ++i)
        expect(hold.update(false, true, 3), "Gate released before the configured hold elapsed");
    expect(!hold.update(false, true, 3), "Gate failed to close after hold");

    for (const auto sampleRate : { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        GateGain gain;
        const auto attack = timeCoefficient(5, sampleRate);
        const auto release = timeCoefficient(25, sampleRate);
        gain.process(0, attack, release);
        float moving = 0.0f;
        for (int i = 0; i < std::lround(0.005 * sampleRate); ++i)
            moving = gain.process(1, attack, release);
        expect(std::abs(moving - 0.63212f) < 0.002f, "Gate attack did not reach its documented time constant");
        gain = GateGain {};
        gain.process(1, attack, release);
        for (int i = 0; i < std::lround(0.025 * sampleRate); ++i)
            moving = gain.process(0, attack, release);
        expect(std::abs(moving - 0.36788f) < 0.002f, "Gate release did not reach its documented time constant");
    }

    const auto reduction = expansionReduction(8, 2, 6, 20);
    expect(std::abs(reduction - 8.0f) < 0.001f && expansionReduction(50, 1, 0, 20) == 0,
           "Expansion ratio or hard-knee unity setting is wrong");
    expect(expansionReduction(100, 3, 18, 10) == 10 && expansionReduction(-10, 3, 12, 10) == 0,
           "Expander did not respect its range or knee boundary");
}

void detectorModes()
{
    auto settings = defaults();
    settings[index(Param::studioGateThreshold)] = -24;
    settings[index(Param::studioGateHold)] = 0;
    settings[index(Param::studioGateAttack)] = 0.5f;
    settings[index(Param::studioGateRelease)] = 20;
    const auto measure = [&](float detector, float link, float highPass, float pitch)
    {
        auto controls = settings;
        controls[index(Param::studioGateDetector)] = detector;
        controls[index(Param::studioGateLink)] = link;
        controls[index(Param::studioGateHighPass)] = highPass;
        DetectorGate gate(DetectorGate::Mode::studio);
        gate.prepare(rate);
        gate.configure(controls, true);
        Stereo output {};
        runFrames(0.3, [&](unsigned i) { output = gate.process({ .08f * sine(i, pitch), .002f }); });
        return std::pair { gate.readings(), output };
    };
    const auto peak = measure(0, 1, 20, 220);
    const auto rms = measure(1, 1, 20, 220);
    const auto independent = measure(0, 0, 20, 220);
    const auto filtered = measure(0, 1, 1000, 65);
    expect(peak.first.open && !rms.first.open, "Peak and RMS modes did not make distinct threshold decisions");
    expect(peak.second[1] > 0.0019f && independent.second[1] < 0.00002f,
           "Stereo link did not share the stronger detector or preserve independent gating");
    expect(!filtered.first.open && peak.first.detectorDb > filtered.first.detectorDb + 10,
           "Detector high pass did not reject low-frequency triggers");
}

void adaptiveAndContinuous()
{
    auto settings = defaults();
    settings[index(Param::adaptiveGateMode)] = 2;
    AdaptiveGate adaptive;
    adaptive.prepare(rate);
    adaptive.configure(settings, true);
    runFrames(2.0, [&](unsigned i)
    {
        const auto signal = 0.001f * sine(i);
        adaptive.process({ signal, signal });
    });
    const auto learned = adaptive.readings().noiseFloorDb;
    expect(learned > -64.0f && learned < -62.0f, "Noise learning did not converge near the input RMS");
    settings[index(Param::adaptiveGateMode)] = 1;
    adaptive.configure(settings, false);
    runFrames(2.0, [&](unsigned i)
    {
        const auto signal = 0.06f * sine(i) * std::exp(-static_cast<float>(i) / rate * 1.5f);
        adaptive.process({ signal, signal });
    });
    expect(std::abs(adaptive.readings().noiseFloorDb - learned) < 0.1f,
           "Adaptive gate learned sustained guitar as noise");
    const auto beforeFreeze = adaptive.readings().noiseFloorDb;
    settings[index(Param::adaptiveGateMode)] = 2;
    settings[index(Param::adaptiveGateFreeze)] = 1;
    adaptive.configure(settings, false);
    runFrames(0.3, [&](unsigned i) { adaptive.process({ .03f * sine(i), .03f * sine(i) }); });
    expect(adaptive.readings().noiseFloorDb == beforeFreeze, "Freeze allowed the noise floor to move");

    QuietSpectrum suppressor;
    suppressor.prepare(rate);
    settings[index(Param::spectralSuppressorLearn)] = 1;
    suppressor.configure(settings, true);
    const auto noise = [](unsigned frame)
    {
        const auto mixed = frame * 1664525u + 1013904223u;
        const auto scrambled = (mixed ^ (mixed >> 11u)) * 2246822519u;
        return 0.002f * (static_cast<float>(scrambled >> 16u) / 32767.5f - 1.0f);
    };
    runFrames(2.0, [&](unsigned i) { const auto n = noise(i); suppressor.process({ n, n }); });
    settings[index(Param::spectralSuppressorLearn)] = 0;
    settings[index(Param::spectralSuppressorFreeze)] = 1;
    suppressor.configure(settings, true);
    double before = 0.0, after = 0.0;
    runFrames(0.4, [&](unsigned i)
    {
        const auto n = noise(i);
        const auto out = suppressor.process({ n, n })[0];
        before += n * n;
        after += out * out;
    });
    expect(after < before * 0.55 && suppressor.reductionDb() > 4, "Continuous suppressor did not reduce profiled noise");
    double toneBefore = 0.0, toneAfter = 0.0;
    runFrames(0.5, [&](unsigned i)
    {
        const auto note = 0.07f * sine(i);
        const auto out = suppressor.process({ note, note })[0];
        if (i > 4800u)
        {
            toneBefore += note * note;
            toneAfter += out * out;
        }
    });
    expect(toneAfter > toneBefore * 0.93, "Continuous suppression damaged a tone well above the learned floor");
    settings[index(Param::spectralSuppressorMix)] = 0;
    suppressor.configure(settings, true);
    expect(suppressor.process({ .02f, -.015f }) == Stereo { .02f, -.015f }, "Zero Mix is not exact dry");
}

void testKeyRouterAndLookahead()
{
    auto values = defaults();
    values[index(Param::output)] = 0;
    values[index(Param::protection)] = 0;
    values[index(Param::studioGateOn)] = 1;
    values[index(Param::studioGateThreshold)] = -32;
    values[index(Param::studioGateSource)] = static_cast<float>(GateKeySource::external);
    values[index(Param::studioGateLookahead)] = 1;
    values[index(Param::studioGateRelease)] = 15;
    static constexpr std::array chain { Effect::studioGate };
    const auto playback = RackPlayback { presetRack({ "gate-test", "Gate test", "", values, CabinetModel::foundry, chain }) };
    const auto latency = Engine::latencyFor(CabinetConvolution::standard, playback.chain.included, rate, true);
    expect(latency == Engine::latency + 144, "Studio gate lookahead is not reported as three milliseconds");

    const auto render = [&](std::size_t blockSize, bool bypass, bool external)
    {
        auto engine = std::make_unique<Engine>();
        engine->prepare(rate);
        std::vector<float> left(48000, 0.003f), right(left.size(), 0.003f), key(left.size(), 0.0f);
        for (unsigned i = 5000; i < 24000; ++i)
            key[i] = 0.10f * sine(i);
        left[1100] = 0.3f;
        for (std::size_t i = 0; i < left.size(); i += blockSize)
        {
            const auto frames = std::min(blockSize, left.size() - i);
            engine->processRack(left.data() + i, right.data() + i, frames, values, {}, playback, defaultTempo, bypass, {},
                                true, { external ? key.data() + i : nullptr, nullptr });
        }
        expect(engine->gateReadings(Slot::studioGate).keyAvailable == external, "External key availability is wrong");
        return left;
    };

    const auto keyed = render(32, false, true);
    const auto equivalent = render(2048, false, true);
    const auto fallback = render(127, false, false);
    const auto bypassed = render(2048, true, true);
    for (std::size_t i = 0; i < keyed.size(); ++i)
        expect(std::abs(keyed[i] - equivalent[i]) < 2.0e-6f && std::isfinite(keyed[i]), "Variable block rendering diverged");
    expect(keyed[12000] > 0.0029f && fallback[12000] < 0.00005f && keyed[41000] < 0.00005f,
           "External key did not open and close the stage independently of its input");
    const auto onset = static_cast<std::size_t>(std::ranges::max_element(bypassed) - bypassed.begin());
    expect(onset == 1100 + latency, "Bypassed gate did not preserve its lookahead delay");

    for (const auto effect : { Effect::standardGate, Effect::hardGate, Effect::softGate, Effect::adaptiveGate,
                              Effect::studioGate, Effect::keyedGate, Effect::spectralSuppressor, Effect::expander })
    {
        EffectPreset preset { effect };
        const auto ids = effectPresetParameters(effect);
        const auto initial = defaults();
        for (std::size_t i = 0; i < ids.size(); ++i)
            preset.settings[i] = initial[index(ids[i])];
        const auto recalled = decodeEffectPreset(encodeEffectPreset(preset));
        expect(recalled && recalled->effect == effect && recalled->settings == preset.settings,
               "Noise control effect preset failed its round trip");
    }
}
} // namespace

void runNoiseControlTests()
{
    gateTiming();
    detectorModes();
    adaptiveAndContinuous();
    testKeyRouterAndLookahead();
}
} // namespace cyfrin::test
