#pragma once

#include "features/cabinets/CabinetModel.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace cyfrin
{
/// Stable identifiers for DSP families and their corresponding rack devices.
enum class Effect : unsigned
{
    gate, compressor, drive, amp, cabinet, equalizer, delay, reverb, chorus, flanger, phaser, tremolo, harmonicTremolo,
    vibrato, rotary, vibe, autoPan, bucketBrigade, tapeEcho, pingPong, reverseDelay, multiTap, duckingDelay, modulatedDelay,
    shimmerDelay, roomReverb, plateReverb, springReverb, chamberReverb, cathedralReverb, ambientReverb, shimmerReverb,
    reverseReverb, convolutionReverb, graphicEq, tenBandEq, highPass, lowPass, wah, autoWah, envelopeFilter, resonantFilter,
    acousticSimulator, transparentOverdrive, bluesOverdrive, midBoostOverdrive, britishDistortion, hardClipDistortion,
    modernDistortion, metalDistortion, siliconFuzz, germaniumFuzz, octaveFuzz, tubeSaturation, tapeSaturation, cleanCrunch,
    opticalCompressor, fetCompressor, guitarSustainer, noiseSuppressor, volumePedal, expander, limiter, cleanBoost,
    analogChorus, dimensionChorus, throughZeroFlanger, multiStagePhaser, digitalDelay, toneStackEq, octaver, pitchShifter,
    detune, harmonizer, expressionPitch, polyphonicPitch, freeze, swell, feedbackSimulator, guitarSynth, stereoWidth,
    phaseInverter, stereoBalance,
    standardGate, hardGate, softGate, adaptiveGate, studioGate, keyedGate, spectralSuppressor,
    redvaleDriveOne, redvaleDriveTwo, redvaleChorus, count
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
                                    Effect::highPass, Effect::lowPass, Effect::wah, Effect::autoWah, Effect::envelopeFilter,
                                    Effect::resonantFilter, Effect::acousticSimulator, Effect::transparentOverdrive,
                                    Effect::bluesOverdrive, Effect::midBoostOverdrive, Effect::britishDistortion,
                                    Effect::hardClipDistortion, Effect::modernDistortion, Effect::metalDistortion,
                                    Effect::siliconFuzz, Effect::germaniumFuzz, Effect::octaveFuzz, Effect::tubeSaturation,
                                    Effect::tapeSaturation, Effect::cleanCrunch,
                                    Effect::opticalCompressor, Effect::fetCompressor, Effect::guitarSustainer,
                                    Effect::noiseSuppressor, Effect::volumePedal, Effect::expander, Effect::limiter,
                                    Effect::cleanBoost, Effect::analogChorus, Effect::dimensionChorus,
                                    Effect::throughZeroFlanger, Effect::multiStagePhaser, Effect::digitalDelay, Effect::toneStackEq,
                                    Effect::octaver, Effect::pitchShifter, Effect::detune, Effect::harmonizer,
                                    Effect::expressionPitch, Effect::polyphonicPitch, Effect::freeze, Effect::swell,
                                    Effect::feedbackSimulator, Effect::guitarSynth, Effect::stereoWidth, Effect::phaseInverter,
                                    Effect::stereoBalance, Effect::standardGate, Effect::hardGate, Effect::softGate,
                                    Effect::adaptiveGate, Effect::studioGate, Effect::keyedGate, Effect::spectralSuppressor,
                                    Effect::redvaleDriveOne, Effect::redvaleDriveTwo, Effect::redvaleChorus };
inline constexpr std::array effectNames { "Gate", "Compressor", "Overdrive", "Amplifier",
                                          "Cabinet", "Parametric EQ", "Stereo Delay", "Hall Reverb", "Stereo Chorus",
                                          "Stereo Flanger", "Four-Stage Phaser", "Stereo Tremolo", "Harmonic Tremolo",
                                          "Stereo Vibrato", "Rotary Speaker", "Optical Vibe", "Stereo Auto-Pan",
                                          "Bucket-Brigade Delay", "Tape Echo", "Ping-Pong Delay", "Reverse Delay",
                                          "Multi-Tap Delay", "Ducking Delay", "Modulated Delay", "Shimmer Delay", "Room Reverb",
                                          "Plate Reverb", "Spring Reverb", "Chamber Reverb", "Cathedral Reverb", "Ambient Reverb",
                                          "Shimmer Reverb", "Reverse Reverb", "Convolution Reverb", "Five-Band EQ",
                                          "Ten-Band EQ", "High-Pass Filter", "Low-Pass Filter", "Wah", "Auto-Wah",
                                          "Envelope Filter", "Resonant Filter", "Acoustic Simulator", "Transparent Overdrive",
                                          "Blues Overdrive", "Mid-Boost Overdrive", "British Distortion",
                                          "Hard-Clipping Distortion", "Modern High-Gain Distortion", "Metal Distortion", "Silicon Fuzz",
                                          "Germanium-Style Fuzz", "Octave Fuzz", "Tube Saturation", "Tape Saturation", "Clean-to-Crunch Drive",
                                          "Optical Compressor", "FET Compressor", "Guitar Sustainer", "Noise Suppressor",
                                          "Volume Pedal", "Expander", "Limiter", "Clean Boost", "Analog Chorus",
                                          "Dimension Chorus", "Through-Zero Flanger", "Multi-Stage Phaser", "Digital Delay",
                                          "Amp-Style EQ", "Octaver", "Pitch Shifter", "Detune", "Harmonizer",
                                          "Expression Pitch", "Polyphonic Pitch", "Freeze", "Swell", "Feedback Simulator", "Guitar Synth",
                                          "Stereo Width", "Phase Inverter", "Stereo Balance",
                                          "Standard Noise Gate", "Hard Noise Gate", "Soft Noise Gate", "Adaptive Noise Gate",
                                          "Studio Noise Gate", "Keyed Noise Gate", "Continuous Noise Suppressor",
                                          "Redvale Drive I", "Redvale Drive II", "Redvale Chorus" };
static_assert(effectNames.size() == effectCount);

/// Stable parameter indices shared by saved presets, automation, and the DSP tables.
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
    cabMicBlend, cabMicInvert, cabMicDelay, cabLevel, cabPan,
    namCalibrateInput, namInputReference, namCalibrateOutput, namOutputReference,
    transparentOn, transparentGain, transparentTone, transparentBlend, transparentLevel,
    bluesOn, bluesGain, bluesBody, bluesTone, bluesLevel,
    midBoostOn, midBoostDrive, midBoostFocus, midBoostMids, midBoostLevel,
    britishOn, britishDrive, britishTight, britishTone, britishLevel,
    hardClipOn, hardClipDrive, hardClipFilter, hardClipAsymmetry, hardClipLevel,
    modernOn, modernDrive, modernTight, modernContour, modernPresence, modernLevel,
    metalOn, metalDrive, metalTight, metalScoopFrequency, metalScoop, metalEdge, metalLevel,
    siliconFuzzOn, siliconFuzzDrive, siliconFuzzBias, siliconFuzzTone, siliconFuzzLevel,
    germaniumFuzzOn, germaniumFuzzDrive, germaniumFuzzTemperature, germaniumFuzzTone, germaniumFuzzLevel,
    octaveFuzzOn, octaveFuzzDrive, octaveFuzzMix, octaveFuzzTone, octaveFuzzLevel,
    tubeSaturationOn, tubeSaturationDrive, tubeSaturationBias, tubeSaturationSag, tubeSaturationTone, tubeSaturationLevel,
    tapeSaturationOn, tapeSaturationDrive, tapeSaturationBump, tapeSaturationWear, tapeSaturationLevel,
    cleanCrunchOn, cleanCrunchDrive, cleanCrunchHeadroom, cleanCrunchTone, cleanCrunchLevel,
    optoOn, optoThreshold, optoAttack, optoMix, optoMakeup,
    fetOn, fetThreshold, fetRatio, fetAttack, fetRelease, fetMix, fetMakeup,
    sustainOn, sustainAmount, sustainBloom, sustainFloor, sustainLevel,
    suppressOn, suppressHiss, suppressHum, suppressFloor, suppressCutoff,
    volumePedalOn, volumePosition,
    expanderOn, expanderThreshold, expanderRatio, expanderAttack, expanderRelease, expanderRange,
    limiterOn, limiterDrive, limiterCeiling, limiterRelease,
    cleanBoostOn, cleanBoostGain,
    analogChorusOn, analogChorusRate, analogChorusDepth, analogChorusTone, analogChorusMix,
    dimensionChorusOn, dimensionChorusDepth, dimensionChorusWidth, dimensionChorusMix,
    throughZeroFlangerOn, throughZeroFlangerRate, throughZeroFlangerDepth, throughZeroFlangerWidth, throughZeroFlangerMix,
    multiStagePhaserOn, multiStagePhaserRate, multiStagePhaserDepth, multiStagePhaserFeedback, multiStagePhaserWidth,
    multiStagePhaserStages, multiStagePhaserMix,
    digitalDelayOn, digitalDelayTime, digitalDelayFeedback, digitalDelayDamping, digitalDelayModulation, digitalDelayMix,
    digitalDelaySync, digitalDelayDivision,
    toneStackEqOn, toneStackBass, toneStackMiddle, toneStackTreble,
    octaverOn, octaverDry, octaverOctave, octaverSub, octaverTone,
    pitchShiftOn, pitchShiftSemitones, pitchShiftFine, pitchShiftMix,
    detuneOn, detuneCents, detuneWidth, detuneMix,
    harmonyOn, harmonyKey, harmonyScale, harmonyInterval, harmonyMix,
    expressionPitchOn, expressionPitchHeel, expressionPitchToe, expressionPitchMix, expressionPitchPosition,
    polyPitchOn, polyPitchShift, polyPitchMix,
    freezeOn, freezeMix, freezeRelease, freezeHold,
    swellOn, swellAttack, swellThreshold, swellMix,
    feedbackOn, feedbackRise, feedbackHarmonic, feedbackLevel,
    guitarSynthOn, guitarSynthWave, guitarSynthCutoff, guitarSynthAttack, guitarSynthMix,
    stereoWidthOn, stereoWidthAmount,
    phaseInverterOn, phaseInvertLeft, phaseInvertRight,
    branchALevel, branchAPan, branchAMute, branchBLevel, branchBPan, branchBMute,
    abyMode,
    stereoBalanceOn, stereoBalancePosition,
    standardGateOn, standardGateThreshold, standardGateAttack, standardGateHold, standardGateRelease, standardGateRange, standardGateHysteresis,
    hardGateOn, hardGateThreshold, hardGateAttack, hardGateHold, hardGateRelease, hardGateRange, hardGateHysteresis, hardGateSensitivity, hardGateHighPass, hardGateLowPass,
    softGateOn, softGateThreshold, softGateSoftness, softGateRelease, softGateRange, softGateAttack, softGateHold, softGateKnee, softGateHysteresis,
    adaptiveGateOn, adaptiveGateSensitivity, adaptiveGateMargin, adaptiveGateSpeed, adaptiveGateRelease, adaptiveGateThreshold, adaptiveGateMinimum, adaptiveGateMaximum, adaptiveGateMode, adaptiveGateFreeze, adaptiveGateRange, adaptiveGateHysteresis,
    studioGateOn, studioGateThreshold, studioGateAttack, studioGateHold, studioGateRelease, studioGateRange, studioGateHysteresis, studioGateDetector, studioGateAverage, studioGateHighPass, studioGateLowPass, studioGateLink, studioGateSource, studioGateLookahead,
    keyedGateOn, keyedGateThreshold, keyedGateAttack, keyedGateHold, keyedGateRelease, keyedGateRange, keyedGateHysteresis, keyedGateSource, keyedGateTrim, keyedGateDetector, keyedGateHighPass, keyedGateLowPass,
    spectralSuppressorOn, spectralSuppressorReduction, spectralSuppressorSensitivity, spectralSuppressorSmoothing, spectralSuppressorMix, spectralSuppressorLearn, spectralSuppressorTilt, spectralSuppressorTransient, spectralSuppressorFreeze, spectralSuppressorMinimum, spectralSuppressorArtifact,
    expanderKnee,
    driveOversampling,
    ampOversampling,
    britishOversampling, modernOversampling, metalOversampling, siliconFuzzOversampling,
    germaniumFuzzOversampling, octaveFuzzOversampling,
    cabRoom,
    redvaleNormalGain, redvaleNormalMaster, redvaleOverdrive, redvaleBright, redvaleCrunch, redvaleStandby,
    pingPongPairs,
    redvaleDriveOneOn, redvaleDriveOneGain, redvaleDriveOneTone, redvaleDriveOneLevel,
    redvaleDriveTwoOn, redvaleDriveTwoGain, redvaleDriveTwoTone, redvaleDriveTwoLevel, redvaleDriveTwoPeak,
    redvaleChorusOn, redvaleChorusRate, redvaleChorusDepth, redvaleChorusDelay, redvaleChorusMix,
    pingPongDottedQuarter, redvaleChorusWide,
    routeMacroA, routeMacroB, routeMacroC, routeMacroD,
    count
};
constexpr auto parameterCount = static_cast<std::size_t>(Param::count);
constexpr auto index(Param parameter) noexcept { return static_cast<std::size_t>(parameter); }
inline constexpr std::array detectorChoices { "Peak", "RMS" };
inline constexpr std::array gateSourceChoices { "Local input", "Dry guitar", "Split input", "External" };
inline constexpr std::array adaptiveGateChoices { "Manual", "Adaptive", "Learn Noise" };
inline constexpr std::array gateLinkChoices { "Independent", "Linked" };
/// Nonlinear processing modes in host and preset order.
enum class OversamplingMode : unsigned { eco, standard, high };
inline constexpr std::array oversamplingChoices { "Eco (2×)", "Standard (4×)", "High (8×)" };

/// Additional oversampling controls and their owning effects in host parameter order.
inline constexpr std::array selectableDriveOversampling {
    std::pair { Effect::britishDistortion, Param::britishOversampling },
    std::pair { Effect::modernDistortion, Param::modernOversampling },
    std::pair { Effect::metalDistortion, Param::metalOversampling },
    std::pair { Effect::siliconFuzz, Param::siliconFuzzOversampling },
    std::pair { Effect::germaniumFuzz, Param::germaniumFuzzOversampling },
    std::pair { Effect::octaveFuzz, Param::octaveFuzzOversampling }
};

/// Find the quality control for a device. Param::count denotes a fixed-ratio device.
constexpr Param oversamplingParameterFor(Effect effect) noexcept
{
    if (effect == Effect::drive)
        return Param::driveOversampling;
    if (effect == Effect::amp)
        return Param::ampOversampling;
    for (const auto& [owner, parameter] : selectableDriveOversampling)
        if (owner == effect)
            return parameter;
    return Param::count;
}

/// Return the labels in the order stored by the parameter.
constexpr std::span<const char* const> oversamplingChoicesFor(Param id) noexcept
{
    if (id == Param::driveOversampling || id == Param::ampOversampling)
        return oversamplingChoices;
    if (id >= Param::britishOversampling && id <= Param::octaveFuzzOversampling)
        return std::span(oversamplingChoices).subspan(1);
    return {};
}

/// Match the discrete per-slot oversampling controls shared by the rig and effect-preset codecs.
constexpr bool isOversamplingParameter(Param id) noexcept
{
    return !oversamplingChoicesFor(id).empty();
}

/// Convert a preset choice index to a mode, using Standard for an invalid index.
constexpr OversamplingMode oversamplingModeFor(float value) noexcept
{
    if (!(value >= 0.0f && value <= 2.0f))
        return OversamplingMode::standard;
    return value >= 1.5f ? OversamplingMode::high
         : value < 0.5f ? OversamplingMode::eco : OversamplingMode::standard;
}

/// Number of inner circuit samples per input frame for a valid mode.
constexpr unsigned oversamplingFactor(OversamplingMode mode) noexcept
{
    return 2u << static_cast<unsigned>(mode);
}

constexpr std::span<const char* const> noiseParameterChoices(Param param) noexcept
{
    switch (param)
    {
        case Param::studioGateDetector:
        case Param::keyedGateDetector: return detectorChoices;
        case Param::studioGateSource:
        case Param::keyedGateSource: return gateSourceChoices;
        case Param::adaptiveGateMode: return adaptiveGateChoices;
        case Param::studioGateLink: return gateLinkChoices;
        default: return {};
    }
}

constexpr bool isNoiseControl(Effect effect) noexcept
{
    return effect == Effect::gate || effect == Effect::noiseSuppressor || effect == Effect::expander
        || (effect >= Effect::standardGate && effect <= Effect::spectralSuppressor);
}

inline constexpr std::array namCalibrationParams { Param::namCalibrateInput, Param::namInputReference,
                                                   Param::namCalibrateOutput, Param::namOutputReference };
inline constexpr std::array branchMixerControls {
    std::array { Param::branchALevel, Param::branchAPan, Param::branchAMute },
    std::array { Param::branchBLevel, Param::branchBPan, Param::branchBMute }
};

/// Associates an effect with its control identifiers.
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
    { Param::acousticSimulatorBody, Param::acousticSimulatorVoice },
    { Param::transparentGain, Param::transparentLevel },
    { Param::bluesGain, Param::bluesLevel },
    { Param::midBoostDrive, Param::midBoostLevel },
    { Param::britishDrive, Param::britishLevel },
    { Param::hardClipDrive, Param::hardClipLevel },
    { Param::modernDrive, Param::modernLevel },
    { Param::metalDrive, Param::metalLevel },
    { Param::siliconFuzzDrive, Param::siliconFuzzLevel },
    { Param::germaniumFuzzDrive, Param::germaniumFuzzLevel },
    { Param::octaveFuzzDrive, Param::octaveFuzzLevel },
    { Param::tubeSaturationDrive, Param::tubeSaturationLevel },
    { Param::tapeSaturationDrive, Param::tapeSaturationLevel },
    { Param::cleanCrunchDrive, Param::cleanCrunchLevel },
    { Param::optoThreshold, Param::optoMakeup },
    { Param::fetThreshold, Param::fetMakeup },
    { Param::sustainAmount, Param::sustainLevel },
    { Param::suppressHiss, Param::suppressCutoff },
    { Param::volumePosition, Param::volumePosition },
    { Param::expanderThreshold, Param::expanderRange },
    { Param::limiterDrive, Param::limiterRelease },
    { Param::cleanBoostGain, Param::cleanBoostGain },
    { Param::analogChorusRate, Param::analogChorusMix },
    { Param::dimensionChorusDepth, Param::dimensionChorusMix },
    { Param::throughZeroFlangerRate, Param::throughZeroFlangerMix },
    { Param::multiStagePhaserRate, Param::multiStagePhaserMix },
    { Param::digitalDelayTime, Param::digitalDelayMix },
    { Param::toneStackBass, Param::toneStackTreble },
    { Param::octaverDry, Param::octaverTone },
    { Param::pitchShiftSemitones, Param::pitchShiftMix },
    { Param::detuneCents, Param::detuneMix },
    { Param::harmonyKey, Param::harmonyMix },
    { Param::expressionPitchHeel, Param::expressionPitchPosition },
    { Param::polyPitchShift, Param::polyPitchMix },
    { Param::freezeMix, Param::freezeRelease },
    { Param::swellAttack, Param::swellMix },
    { Param::feedbackRise, Param::feedbackLevel },
    { Param::guitarSynthWave, Param::guitarSynthMix },
    { Param::stereoWidthAmount, Param::stereoWidthAmount },
    { Param::phaseInvertLeft, Param::phaseInvertRight },
    { Param::stereoBalancePosition, Param::stereoBalancePosition },
    { Param::standardGateThreshold, Param::standardGateHysteresis },
    { Param::hardGateThreshold, Param::hardGateLowPass },
    { Param::softGateThreshold, Param::softGateHysteresis },
    { Param::adaptiveGateSensitivity, Param::adaptiveGateHysteresis },
    { Param::studioGateThreshold, Param::studioGateLookahead },
    { Param::keyedGateThreshold, Param::keyedGateLowPass },
    { Param::spectralSuppressorReduction, Param::spectralSuppressorArtifact },
    { Param::redvaleDriveOneGain, Param::redvaleDriveOneLevel },
    { Param::redvaleDriveTwoGain, Param::redvaleDriveTwoPeak },
    { Param::redvaleChorusRate, Param::redvaleChorusMix }
}};

/// Defines the stable host ID, range, default, and units of one portable control.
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
/// Full parameter bank in engineering units, indexed by @c Param.
using Values = std::array<float, parameterCount>;

extern const std::array<Parameter, parameterCount> parameters;
extern const std::array<Param, effectCount> effectSwitches;

/// Portable rig data with parameter settings, routing, and display metadata.
struct Preset
{
    const char* id;
    const char* name;
    const char* category;
    Values values;
    CabinetModel cabinet = CabinetModel::foundry;
    std::span<const Effect> chain {};
    const char* artist = "";
    /// Let a stock amp preset with explicit routing carry an already loaded custom cabinet IR.
    bool preserveCustomCabinet = false;
    /// Factory microphone recalled with the modeled cabinet.
    CabinetMicrophone microphone = CabinetMicrophone::factory;
    /// Optional installed effect that factory scenes A and B can bypass or enable independently.
    std::optional<Effect> liveSceneSwitch = std::nullopt;
};

/// Return the default engineering-unit values for a complete bank.
Values defaults() noexcept;
/// Clamp the supplied bank to the advertised parameter ranges.
Values bounded(Values values) noexcept;
/// Return a borrowed view over the built-in base preset catalog.
std::span<const Preset> factoryPresets();
/// Return the catalog presented by Studio, including the extended preset groups.
std::span<const Preset> studioPresets();
/// Map the supplied description to a portable parameter snapshot.
Values recommendTone(std::string_view description);
/// Validate the legacy order as a permutation of the supported effect identifiers.
bool isValid(Order order) noexcept;
} // namespace cyfrin
