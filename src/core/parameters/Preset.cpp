#include "core/parameters/Preset.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace cyfrin
{
const std::array<Parameter, parameterCount> parameters {{
    { "input", "Input", "dB", -24, 18, 0, 0.1f },
    { "output", "Output", "dB", -36, 12, -3, 0.1f },
    { "mix", "Mix", "%", 0, 100, 100, 1 },
    { "bypass", "Global bypass", "", 0, 1, 0, 1, true },
    { "protection", "Output protection", "", 0, 1, 1, 1, true },
    { "gate_on", "Gate", "", 0, 1, 0, 1, true },
    { "gate_threshold", "Threshold", "dB", -90, -20, -64, 0.1f },
    { "gate_release", "Release", "ms", 35, 600, 160, 1 },
    { "comp_on", "Compressor", "", 0, 1, 0, 1, true },
    { "comp_threshold", "Threshold", "dB", -50, 0, -22, 0.1f },
    { "comp_ratio", "Ratio", ":1", 1, 12, 3, 0.1f },
    { "comp_attack", "Attack", "ms", 1, 80, 14, 0.1f },
    { "comp_release", "Release", "ms", 30, 550, 145, 1 },
    { "comp_makeup", "Makeup", "dB", 0, 18, 4, 0.1f },
    { "drive_on", "Overdrive", "", 0, 1, 1, 1, true },
    { "drive_gain", "Gain", "%", 0, 100, 36, 1 },
    { "drive_tone", "Tone", "%", 0, 100, 48, 1 },
    { "drive_level", "Level", "dB", -18, 12, 0, 0.1f },
    { "amp_on", "Amplifier", "", 0, 1, 1, 1, true },
    { "amp_gain", "Gain", "%", 0, 100, 45, 1 },
    { "amp_bass", "Bass", "dB", -12, 12, 1, 0.1f },
    { "amp_middle", "Middle", "dB", -12, 12, 3, 0.1f },
    { "amp_treble", "Treble", "dB", -12, 12, -1, 0.1f },
    { "amp_presence", "Presence", "dB", -9, 9, 1, 0.1f },
    { "amp_sag", "Sag", "%", 0, 100, 28, 1 },
    { "amp_master", "Master", "dB", -24, 6, -7, 0.1f },
    { "cab_on", "Cabinet", "", 0, 1, 1, 1, true },
    { "cab_low_cut", "Low cut", "Hz", 25, 250, 68, 1 },
    { "cab_high_cut", "High cut", "Hz", 2500, 14000, 6750, 1 },
    { "eq_on", "Parametric EQ", "", 0, 1, 0, 1, true },
    { "eq_frequency", "Frequency", "Hz", 60, 10000, 1200, 1 },
    { "eq_gain", "Gain", "dB", -18, 18, 2, 0.1f },
    { "eq_q", "Q", "", 0.3f, 6, 0.8f, 0.01f },
    { "delay_on", "Stereo Delay", "", 0, 1, 0, 1, true },
    { "delay_time", "Time", "ms", 35, 1500, 348, 1 },
    { "delay_feedback", "Feedback", "%", 0, 82, 30, 1 },
    { "delay_mix", "Mix", "%", 0, 70, 19, 1 },
    { "delay_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "delay_division", "Beat length", "", 0, 3, 0, 1 },
    { "reverb_on", "Hall Reverb", "", 0, 1, 0, 1, true },
    { "reverb_decay", "Decay", "s", 0.3f, 8, 2.4f, 0.1f },
    { "reverb_damping", "Damping", "Hz", 1000, 11000, 4200, 1 },
    { "reverb_mix", "Mix", "%", 0, 65, 15, 1 },
    { "nam_input", "Capture input", "dB", -24, 18, 0, 0.1f },
    { "nam_output", "Capture output", "dB", -24, 18, 0, 0.1f },
    { "branch_blend", "Parallel branch B", "%", 0, 100, 50, 1 }
}};

const std::array<Param, effectCount> effectSwitches { Param::gateOn, Param::compOn, Param::driveOn, Param::ampOn,
    Param::cabOn, Param::eqOn, Param::delayOn, Param::reverbOn };

Values defaults() noexcept
{
    Values values {};
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = parameters[i].initial;
    return values;
}

Values bounded(Values values) noexcept
{
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const auto& p = parameters[i];
        const auto safe = std::isfinite(values[i]) ? std::clamp(values[i], p.minimum, p.maximum) : p.initial;
        values[i] = p.toggle ? (safe >= 0.5f ? 1.0f : 0.0f) : safe;
    }
    return values;
}

std::span<const Preset> factoryPresets()
{
    static const auto presets = []
    {
        auto lead = defaults();
        lead[index(Param::driveGain)] = 22;
        for (const auto effect : { Param::gateOn, Param::compOn, Param::eqOn, Param::delayOn, Param::reverbOn })
            lead[index(effect)] = 1;
        auto clean = lead;
        clean[index(Param::driveOn)] = 0;
        clean[index(Param::ampGain)] = 5;
        clean[index(Param::ampMaster)] = 0;
        clean[index(Param::compRatio)] = 2;
        clean[index(Param::delayOn)] = 0;
        clean[index(Param::reverbMix)] = 11;
        clean[index(Param::eqGain)] = -1;
        auto breakup = clean;
        breakup[index(Param::driveOn)] = 1;
        breakup[index(Param::driveGain)] = 9;
        breakup[index(Param::ampGain)] = 22;
        breakup[index(Param::ampMaster)] = -5;
        breakup[index(Param::ampTreble)] = 0.5f;
        auto ambient = lead;
        ambient[index(Param::ampGain)] = 28;
        ambient[index(Param::driveOn)] = 0;
        ambient[index(Param::delayTime)] = 450;
        ambient[index(Param::delayFeedback)] = 48;
        ambient[index(Param::delayMix)] = 29;
        ambient[index(Param::reverbDecay)] = 5.0f;
        ambient[index(Param::reverbMix)] = 31;
        return std::array {
            Preset { "singing-lead", "Singing Lead", "Melodic lead", lead },
            Preset { "crystal-clean", "Crystal Clean", "Clean", clean },
            Preset { "warm-breakup", "Warm Breakup", "Blues", breakup },
            Preset { "distant-lights", "Distant Lights", "Ambient", ambient }
        };
    }();
    return presets;
}

std::span<const Preset> studioPresets()
{
    static const auto presets = []
    {
        auto lead = defaults();
        auto clean = lead;
        clean[index(Param::driveOn)] = 0;
        clean[index(Param::ampGain)] = 8;
        clean[index(Param::ampMaster)] = -1;
        auto crunch = lead;
        crunch[index(Param::driveGain)] = 68;
        crunch[index(Param::driveTone)] = 57;
        crunch[index(Param::ampGain)] = 58;
        crunch[index(Param::ampMaster)] = -8;
        return std::array {
            Preset { "vesper-lead", "Vesper Lead", "Lead", lead },
            Preset { "vesper-clean", "Vesper Clean", "Clean", clean },
            Preset { "ember-crunch", "Ember Crunch", "Distortion", crunch }
        };
    }();
    return presets;
}

Values recommendTone(std::string_view description)
{
    std::string text(description.substr(0, 2048));
    for (auto& character : text)
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    const auto has = [&text](std::string_view phrase) { return text.find(phrase) != std::string::npos; };
    const auto presets = factoryPresets();
    auto result = presets[has("clean") ? 1u : has("blues") || has("breakup") ? 2u : has("ambient") ? 3u : 0u].values;
    if (has("warm"))
        result[index(Param::ampTreble)] -= 2;
    if (has("bright"))
        result[index(Param::ampPresence)] += 3;
    if (has("sustain"))
        result[index(Param::compMakeup)] += 2;
    if (has("spacious"))
        result[index(Param::reverbMix)] += 9;
    if (has("stereo delay"))
        result[index(Param::delayOn)] = 1;
    if (has("no delay") || has("dry"))
        result[index(Param::delayOn)] = 0;
    if (has("no reverb") || has("dry"))
        result[index(Param::reverbOn)] = 0;
    return bounded(result);
}

bool isValid(Order order) noexcept
{
    unsigned seen = 0;
    for (auto effect : order)
    {
        const auto position = static_cast<unsigned>(effect);
        if (position >= effectCount || (seen & (1u << position)) != 0)
            return false;
        seen |= 1u << position;
    }
    return true;
}
} // namespace cyfrin
