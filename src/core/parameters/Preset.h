#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace cyfrin
{
enum class Effect : unsigned
{
    gate, compressor, drive, amp, cabinet, equalizer, delay, reverb, chorus, flanger, phaser, tremolo, harmonicTremolo,
    vibrato, rotary, vibe, autoPan, bucketBrigade, tapeEcho, pingPong, count
};
constexpr auto effectCount = static_cast<std::size_t>(Effect::count);
using Order = std::array<Effect, effectCount>;
inline constexpr Order serialOrder { Effect::gate, Effect::compressor, Effect::drive, Effect::amp,
                                    Effect::cabinet, Effect::equalizer, Effect::delay, Effect::reverb, Effect::chorus,
                                    Effect::flanger, Effect::phaser, Effect::tremolo, Effect::harmonicTremolo,
                                    Effect::vibrato, Effect::rotary, Effect::vibe, Effect::autoPan,
                                    Effect::bucketBrigade, Effect::tapeEcho, Effect::pingPong };
inline constexpr std::array effectNames { "Gate", "Compressor", "Overdrive", "Amplifier",
                                          "Cabinet", "Parametric EQ", "Stereo Delay", "Hall Reverb", "Stereo Chorus",
                                          "Stereo Flanger", "Four-Stage Phaser", "Stereo Tremolo", "Harmonic Tremolo",
                                          "Stereo Vibrato", "Rotary Speaker", "Optical Vibe", "Stereo Auto-Pan",
                                          "Bucket-Brigade Delay", "Tape Echo", "Ping-Pong Delay" };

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
    chorusOn, chorusRate, chorusDepth, chorusWidth, chorusMix,
    flangerOn, flangerRate, flangerDepth, flangerFeedback, flangerWidth, flangerMix,
    phaserOn, phaserRate, phaserDepth, phaserFeedback, phaserWidth, phaserMix,
    tremoloOn, tremoloRate, tremoloDepth, tremoloShape, tremoloWidth,
    harmonicTremoloOn, harmonicTremoloRate, harmonicTremoloDepth, harmonicTremoloCrossover, harmonicTremoloWidth,
    vibratoOn, vibratoRate, vibratoDepth, vibratoWidth,
    rotaryOn, rotaryRate, rotaryDepth, rotaryWidth, rotaryMix,
    vibeOn, vibeRate, vibeDepth, vibeWidth, vibeMode,
    autoPanOn, autoPanRate, autoPanDepth, autoPanShape,
    bbdOn, bbdTime, bbdFeedback, bbdModulation, bbdMix, bbdSync, bbdDivision,
    tapeOn, tapeTime, tapeFeedback, tapeWow, tapeFlutter, tapeDrive, tapeMix, tapeSync, tapeDivision,
    pingPongOn, pingPongTime, pingPongFeedback, pingPongStart, pingPongMix, pingPongSync, pingPongDivision,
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
    { Param::reverbDecay, Param::reverbMix },
    { Param::chorusRate, Param::chorusMix },
    { Param::flangerRate, Param::flangerMix },
    { Param::phaserRate, Param::phaserMix },
    { Param::tremoloRate, Param::tremoloWidth },
    { Param::harmonicTremoloRate, Param::harmonicTremoloWidth },
    { Param::vibratoRate, Param::vibratoWidth },
    { Param::rotaryRate, Param::rotaryMix },
    { Param::vibeRate, Param::vibeMode },
    { Param::autoPanRate, Param::autoPanShape },
    { Param::bbdTime, Param::bbdMix },
    { Param::tapeTime, Param::tapeMix },
    { Param::pingPongTime, Param::pingPongMix }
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
