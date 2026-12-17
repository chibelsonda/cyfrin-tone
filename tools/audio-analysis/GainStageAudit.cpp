#include "GainStageAudit.h"

#include "core/audio/Engine.h"
#include "core/audio/OfflinePresetRender.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using namespace cyfrin;

constexpr std::array driveStages {
    Effect::drive, Effect::transparentOverdrive, Effect::bluesOverdrive, Effect::midBoostOverdrive,
    Effect::britishDistortion, Effect::hardClipDistortion, Effect::modernDistortion, Effect::metalDistortion,
    Effect::siliconFuzz, Effect::germaniumFuzz, Effect::octaveFuzz, Effect::tubeSaturation, Effect::tapeSaturation,
    Effect::cleanCrunch, Effect::redvaleDriveOne, Effect::redvaleDriveTwo
};
constexpr unsigned probeHz = 7001;
constexpr float probePeak = 0.25f;
constexpr std::array probeRates { 44100u, 48000u, 96000u };

struct Levels
{
    double peak = 0, power = 0, dc = 0;
    std::size_t fullScale = 0;
};

struct ProbeReading
{
    Levels levels;
    double nonHarmonicDb, callbackP99Us;
};

double powerDb(double power) { return 10.0 * std::log10(std::max(1.0e-20, power)); }

Levels measure(std::span<const float> signal)
{
    Levels levels;
    for (const auto sample : signal)
    {
        if (!std::isfinite(sample))
            throw std::runtime_error("The audited stage produced a non-finite sample");
        const auto value = static_cast<double>(sample);
        levels.peak = std::max(levels.peak, std::abs(value));
        levels.power += value * value;
        levels.dc += value;
        levels.fullScale += std::abs(value) >= 1.0;
    }
    levels.power /= static_cast<double>(signal.size());
    levels.dc /= static_cast<double>(signal.size());
    return levels;
}

// A one-second coherent interval has integral-Hz bins. Sum DC and the
// in-band harmonics to separate them from the other energy in the render.
double nonHarmonicDb(std::span<const float> signal, unsigned rate, Levels levels)
{
    auto harmonicPower = levels.dc * levels.dc;
    for (unsigned hz = probeHz; hz < rate / 2; hz += probeHz)
    {
        const auto angle = 2.0 * std::numbers::pi * hz / rate;
        const auto coefficient = 2.0 * std::cos(angle);
        double current = 0, previous = 0;
        for (const auto sample : signal)
        {
            const auto next = sample + coefficient * current - previous;
            previous = current;
            current = next;
        }
        harmonicPower += 2.0 * (current * current + previous * previous - coefficient * current * previous)
            / (static_cast<double>(rate) * rate);
    }
    return powerDb(std::max(0.0, levels.power - harmonicPower) / std::max(1.0e-20, levels.power));
}

Wave probe(unsigned rate)
{
    Wave signal { rate, std::vector<float>(2 * rate), {} };
    const auto phase = 2.0 * std::numbers::pi * probeHz / rate;
    for (std::size_t i = 0; i < signal.left.size(); ++i)
        signal.left[i] = probePeak * static_cast<float>(std::sin(phase * static_cast<double>(i)));
    return signal;
}

/// Render a known probe through the specified rig, compensating for its delay before measuring the result.
ProbeReading measureProbe(const Preset& preset, unsigned rate, std::size_t latency)
{
    Engine engine;
    engine.prepare(rate);
    const RackPlayback playback { presetRack(preset) };
    std::vector<double> callbackTimes;
    callbackTimes.reserve(rate / 128);
    std::size_t rendered = 0;
    const auto audio = renderOfflineAudio(probe(rate), latency, 0, [&](float* left, float* right, std::size_t frames)
    {
        const auto start = std::chrono::steady_clock::now();
        renderOfflinePresetBlock(engine, left, right, frames, preset, playback);
        const auto elapsed = std::chrono::steady_clock::now() - start;
        if (rendered >= rate && frames == 128)
            callbackTimes.push_back(std::chrono::duration<double, std::micro>(elapsed).count());
        rendered += frames;
    });
    std::ranges::sort(callbackTimes);
    const auto steady = std::span(audio.left).last(rate);
    const auto levels = measure(steady);
    return { levels, nonHarmonicDb(steady, rate, levels), callbackTimes[callbackTimes.size() * 99 / 100] };
}

void writeLevels(std::ostream& out, const Levels& levels)
{
    out << powerDb(levels.peak * levels.peak) << ',' << powerDb(levels.power)
        << ',' << levels.dc << ',' << levels.fullScale;
}

/// Measure one effect between dry input and its output, keeping the other stages outside the comparison.
void auditStage(std::ostream& out, std::string_view name, Effect stage, Values controls, const Wave& di, bool protection)
{
    const std::array chain { stage };
    const auto effectIndex = static_cast<std::size_t>(stage);
    controls[index(effectSwitches[effectIndex])] = 1.0f;
    controls[index(Param::output)] = 0.0f;
    controls[index(Param::protection)] = protection ? 1.0f : 0.0f;
    Preset preset { "audit", "Audit", "", controls, CabinetModel::foundry, chain };
    const auto members = presetRack(preset).included;

    for (const auto rate : probeRates)
    {
        const auto latency = Engine::latencyFor(CabinetConvolution::standard, members, rate);
        const auto measurement = measureProbe(preset, rate, latency);
        out << name << ",probe," << rate << ',';
        writeLevels(out, measurement.levels);
        out << ',' << measurement.nonHarmonicDb << ',' << latency << ',' << measurement.callbackP99Us << '\n';
    }
    for (const auto trim : { -6.0f, 0.0f, 6.0f })
    {
        preset.values[index(Param::input)] = trim;
        const auto render = renderOfflinePreset(di, preset);
        out << name << ",DI " << trim << " dB," << di.rate << ',';
        writeLevels(out, measure(render.left));
        out << ",,,\n";
    }
}
} // namespace

void writeGainStageAudit(const std::filesystem::path& input, std::ostream& report, bool protection)
{
    constexpr auto maximumSeconds = 60u;
    const auto di = cyfrin::readWave(input, maximumSeconds * 192000u, 96u * 1024u * 1024u);
    if (!di.right.empty() || di.left.size() > maximumSeconds * di.rate)
        throw std::runtime_error("Provide a mono guitar DI up to 60 seconds long");
    if (!std::ranges::any_of(di.left, [](float value) { return std::abs(value) > 1.0e-5f; }))
        throw std::runtime_error("Provide a DI with audible guitar input");

    report << std::fixed << std::setprecision(4);
    report << "stage,input,rate_hz,peak_dbfs,rms_dbfs,dc,full_scale_frames,non_harmonic_dbr,latency_samples,callback_p99_us_128\n";
    using namespace cyfrin;
    for (std::size_t i = 0; i < ampModelNames.size(); ++i)
    {
        auto values = defaults();
        values[index(Param::ampModel)] = static_cast<float>(i);
        values[index(Param::ampGain)] = 85.0f;
        auditStage(report, ampModelNames[i], Effect::amp, values, di, protection);
    }
    for (const auto effect : driveStages)
    {
        auto values = defaults();
        const auto i = static_cast<std::size_t>(effect);
        const auto gain = effectControls[i].first;
        values[index(gain)] = parameters[index(gain)].maximum;
        auditStage(report, parameters[index(effectSwitches[i])].id, effect, values, di, protection);
    }
}
