#pragma once

#include "features/cabinets/CabinetModel.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace cyfrin
{
enum class Effect : unsigned
{
    gate, compressor, drive, amp, cabinet, equalizer, delay, reverb, chorus, flanger, phaser, tremolo, harmonicTremolo,
    vibrato, rotary, vibe, autoPan, bucketBrigade, tapeEcho, pingPong, reverseDelay, multiTap, duckingDelay, modulatedDelay,
    shimmerDelay, roomReverb, plateReverb, springReverb, chamberReverb, cathedralReverb, ambientReverb, shimmerReverb,
    reverseReverb, convolutionReverb, graphicEq, tenBandEq, highPass, lowPass, wah, autoWah, envelopeFilter, resonantFilter, acousticSimulator, count
};
constexpr auto effectCount = static_cast<std::size_t>(Effect::count);
using Order = std::array<Effect, effectCount>;
inline constexpr Order serialOrder { Effect::gate, Effect::compressor, Effect::drive, Effect::amp,
                                    Effect::cabinet, Effect::equalizer, Effect::delay, Effect::reverb, Effect::chorus,
                                    Effect::flanger, Effect::phaser, Effect::tremolo, Effect::harmonicTremolo,
                                    Effect::vibrato, Effect::rotary, Effect::vibe, Effect::autoPan,
                                    Effect::bucketBrigade, Effect::tapeEcho, Effect::pingPong, Effect::reverseDelay,
                                    Effect::multiTap, Effect::duckingDelay, Effect::modulatedDelay, Effect::shimmerDelay,
                                    Effect::roomReverb, Effect::plateReverb, Effect::springReverb, Effect::chamberReverb,
                                    Effect::cathedralReverb, Effect::ambientReverb, Effect::shimmerReverb,
                                    Effect::reverseReverb, Effect::convolutionReverb, Effect::graphicEq, Effect::tenBandEq,
                                    Effect::highPass, Effect::lowPass, Effect::wah, Effect::autoWah, Effect::envelopeFilter, Effect::resonantFilter, Effect::acousticSimulator };
inline constexpr std::array effectNames { "Gate", "Compressor", "Overdrive", "Amplifier",
                                          "Cabinet", "Parametric EQ", "Stereo Delay", "Hall Reverb", "Stereo Chorus",
                                          "Stereo Flanger", "Four-Stage Phaser", "Stereo Tremolo", "Harmonic Tremolo",
                                          "Stereo Vibrato", "Rotary Speaker", "Optical Vibe", "Stereo Auto-Pan",
                                          "Bucket-Brigade Delay", "Tape Echo", "Ping-Pong Delay", "Reverse Delay",
                                          "Multi-Tap Delay", "Ducking Delay", "Modulated Delay", "Shimmer Delay", "Room Reverb",
                                          "Plate Reverb", "Spring Reverb", "Chamber Reverb", "Cathedral Reverb", "Ambient Reverb",
                                          "Shimmer Reverb", "Reverse Reverb", "Convolution Reverb", "Five-Band EQ",
                                          "Ten-Band EQ", "High-Pass Filter", "Low-Pass Filter", "Wah", "Auto-Wah", "Envelope Filter", "Resonant Filter", "Acoustic Simulator" };
static_assert(effectNames.size() == effectCount);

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
    reverseOn, reverseTime, reverseFeedback, reverseTone, reverseMix, reverseSync, reverseDivision,
    multiTapOn, multiTapTime, multiTapFeedback, multiTapSpread, multiTapMix, multiTapSync, multiTapDivision,
    duckingOn, duckingTime, duckingFeedback, duckingAmount, duckingRelease, duckingMix, duckingSync, duckingDivision,
    modDelayOn, modDelayTime, modDelayFeedback, modDelayRate, modDelayDepth, modDelayMix, modDelaySync, modDelayDivision,
    shimmerOn, shimmerTime, shimmerFeedback, shimmerAmount, shimmerMix, shimmerSync, shimmerDivision,
    roomOn, roomPreDelay, roomDecay, roomSize, roomDamping, roomDiffusion, roomModulation, roomLowCut, roomHighCut,
    roomWidth, roomMix,
    plateOn, platePreDelay, plateDecay, plateSize, plateDamping, plateDiffusion, plateModulation, plateLowCut,
    plateHighCut, plateWidth, plateMix,
    springOn, springPreDelay, springDecay, springSize, springDamping, springDiffusion, springModulation, springLowCut,
    springHighCut, springWidth, springMix,
    chamberOn, chamberPreDelay, chamberDecay, chamberSize, chamberDamping, chamberDiffusion, chamberModulation,
    chamberLowCut, chamberHighCut, chamberWidth, chamberMix,
    cathedralOn, cathedralPreDelay, cathedralDecay, cathedralSize, cathedralDamping, cathedralDiffusion, cathedralModulation,
    cathedralLowCut, cathedralHighCut, cathedralWidth, cathedralMix,
    ambientOn, ambientPreDelay, ambientDecay, ambientSize, ambientDamping, ambientDiffusion, ambientModulation,
    ambientLowCut, ambientHighCut, ambientWidth, ambientMix,
    shimmerReverbOn, shimmerReverbPreDelay, shimmerReverbDecay, shimmerReverbSize, shimmerReverbDamping,
    shimmerReverbDiffusion, shimmerReverbAmount, shimmerReverbModulation, shimmerReverbLowCut, shimmerReverbHighCut,
    shimmerReverbWidth, shimmerReverbMix,
    reverseReverbOn, reverseReverbPreDelay, reverseReverbDecay, reverseReverbSize, reverseReverbDamping,
    reverseReverbDiffusion, reverseReverbLength, reverseReverbModulation, reverseReverbLowCut, reverseReverbHighCut,
    reverseReverbWidth, reverseReverbMix,
    convolutionReverbOn, convolutionReverbPreDelay, convolutionReverbDecay, convolutionReverbSize,
    convolutionReverbDamping, convolutionReverbDiffusion, convolutionReverbModulation, convolutionReverbLowCut,
    convolutionReverbHighCut, convolutionReverbWidth, convolutionReverbMix,
    graphicEqOn, graphicEqLow, graphicEqLowMid, graphicEqMid, graphicEqHighMid, graphicEqHigh,
    tenBandEqOn, tenBandEq31, tenBandEq62, tenBandEq125, tenBandEq250, tenBandEq500,
    tenBandEq1k, tenBandEq2k, tenBandEq4k, tenBandEq8k, tenBandEq16k,
    highPassOn, highPassCutoff, highPassSlope,
    lowPassOn, lowPassCutoff, lowPassSlope,
    wahOn, wahPosition,
    autoWahOn, autoWahSensitivity, autoWahRange, autoWahAttack, autoWahRelease,
    envelopeFilterOn, envelopeFilterCutoff, envelopeFilterResonance, envelopeFilterDepth, envelopeFilterSensitivity,
    envelopeFilterAttack, envelopeFilterRelease, envelopeFilterMode,
    resonantFilterOn, resonantFilterFrequency, resonantFilterResonance, resonantFilterMix, resonantFilterMode,
    acousticSimulatorOn, acousticSimulatorBody, acousticSimulatorAir, acousticSimulatorMix, acousticSimulatorVoice,
    ampModel, ampDepth, ampHeadroom, ampBright, ampBias, ampResonance, ampTight, ampCut, ampChime,
    ampChannelMix, ampBoost, ampDamping, ampLead, ampFocus, ampCascade, ampBloom, ampFat, ampSustain, ampSilk,
    ampLowDrive, ampContour, ampWarmth, ampPad, ampNotchFrequency, ampNotch, ampDriveBlend, ampDeep,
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
    { Param::pingPongTime, Param::pingPongMix },
    { Param::reverseTime, Param::reverseMix },
    { Param::multiTapTime, Param::multiTapMix },
    { Param::duckingTime, Param::duckingMix },
    { Param::modDelayTime, Param::modDelayMix },
    { Param::shimmerTime, Param::shimmerMix },
    { Param::roomPreDelay, Param::roomMix },
    { Param::platePreDelay, Param::plateMix },
    { Param::springPreDelay, Param::springMix },
    { Param::chamberPreDelay, Param::chamberMix },
    { Param::cathedralPreDelay, Param::cathedralMix },
    { Param::ambientPreDelay, Param::ambientMix },
    { Param::shimmerReverbPreDelay, Param::shimmerReverbMix },
    { Param::reverseReverbPreDelay, Param::reverseReverbMix },
    { Param::convolutionReverbPreDelay, Param::convolutionReverbMix },
    { Param::graphicEqLow, Param::graphicEqHigh },
    { Param::tenBandEq31, Param::tenBandEq16k },
    { Param::highPassCutoff, Param::highPassSlope },
    { Param::lowPassCutoff, Param::lowPassSlope },
    { Param::wahPosition, Param::wahPosition },
    { Param::autoWahSensitivity, Param::autoWahRelease },
    { Param::envelopeFilterCutoff, Param::envelopeFilterMode },
    { Param::resonantFilterFrequency, Param::resonantFilterMode },
    { Param::acousticSimulatorBody, Param::acousticSimulatorVoice }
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
    CabinetModel cabinet = CabinetModel::foundry;
};

Values defaults() noexcept;
Values bounded(Values values) noexcept;
std::span<const Preset> factoryPresets();
std::span<const Preset> studioPresets();
Values recommendTone(std::string_view description);
bool isValid(Order order) noexcept;
} // namespace cyfrin
