#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace cyfrin
{
enum class Effect : unsigned { gate, compressor, drive, amp, cabinet, equalizer, delay, reverb, count };
constexpr auto effectCount = static_cast<std::size_t>(Effect::count);
using Order = std::array<Effect, effectCount>;
inline constexpr Order serialOrder { Effect::gate, Effect::compressor, Effect::drive, Effect::amp,
                                    Effect::cabinet, Effect::equalizer, Effect::delay, Effect::reverb };
inline constexpr std::array effectNames { "Gate", "Compressor", "Overdrive", "Amplifier",
                                          "Cabinet", "Parametric EQ", "Stereo Delay", "Hall Reverb" };

enum class Param : unsigned
{
    input, output, mix, bypass, protection,
    gateOn, gateThreshold, gateRelease,
    compOn, compThreshold, compRatio, compAttack, compRelease, compMakeup,
    driveOn, driveGain, driveTone, driveLevel,
    ampOn, ampGain, ampBass, ampMiddle, ampTreble, ampPresence, ampSag, ampMaster,
    cabOn, cabLowCut, cabHighCut,
    eqOn, eqFrequency, eqGain, eqQ,
    delayOn, delayTime, delayFeedback, delayMix, delaySync, delayDivision,
    reverbOn, reverbDecay, reverbDamping, reverbMix,
    namInput, namOutput, branchBlend,
    count
};
constexpr auto parameterCount = static_cast<std::size_t>(Param::count);
constexpr auto index(Param parameter) noexcept { return static_cast<std::size_t>(parameter); }

struct EffectControls
{
    Param first, last;
};

inline constexpr std::array<EffectControls, effectCount> effectControls {{
    { Param::gateThreshold, Param::gateRelease },
    { Param::compThreshold, Param::compMakeup },
    { Param::driveGain, Param::driveLevel },
    { Param::ampGain, Param::ampMaster },
    { Param::cabLowCut, Param::cabHighCut },
    { Param::eqFrequency, Param::eqQ },
    { Param::delayTime, Param::delayMix },
    { Param::reverbDecay, Param::reverbMix }
}};

struct Parameter
{
    const char* id;
    const char* name;
    const char* unit;
    float minimum;
    float maximum;
    float initial;
    float step;
    bool toggle = false;
};
using Values = std::array<float, parameterCount>;

extern const std::array<Parameter, parameterCount> parameters;
extern const std::array<Param, effectCount> effectSwitches;

struct Preset
{
    const char* id;
    const char* name;
    const char* category;
    Values values;
};

Values defaults() noexcept;
Values bounded(Values values) noexcept;
std::span<const Preset> factoryPresets();
std::span<const Preset> studioPresets();
Values recommendTone(std::string_view description);
bool isValid(Order order) noexcept;
} // namespace cyfrin
