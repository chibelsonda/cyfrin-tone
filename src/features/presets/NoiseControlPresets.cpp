#include "features/presets/NoiseControlPresets.h"

#include "features/amplifiers/AmpModel.h"

#include <initializer_list>
#include <utility>

namespace cyfrin
{
namespace
{
Preset noiseRig(const char* id, const char* name, AmpModel amp, CabinetModel cabinet,
                std::span<const Effect> chain, std::initializer_list<std::pair<Param, float>> overrides)
{
    auto settings = defaults();
    settings[index(Param::ampModel)] = static_cast<float>(index(amp));
    for (const auto control : effectSwitches)
        settings[index(control)] = 0.0f;
    for (const auto effect : chain)
        settings[index(effectSwitches[static_cast<std::size_t>(effect)])] = 1.0f;
    for (const auto& [control, value] : overrides)
        settings[index(control)] = value;
    return { id, name, "Noise control", bounded(settings), cabinet, chain };
}
} // namespace

void enablePresetInputGate(Values& settings) noexcept
{
    // The 100 ms hold and 400 ms release keep the default gate gentle on a decaying lead.
    settings[index(Param::softGateOn)] = 1.0f;
    settings[index(Param::softGateThreshold)] = -60.0f;
    settings[index(Param::softGateSoftness)] = 40.0f;
    settings[index(Param::softGateRange)] = 15.0f;
    settings[index(Param::softGateAttack)] = 2.0f;
    settings[index(Param::softGateHold)] = 100.0f;
    settings[index(Param::softGateRelease)] = 400.0f;
    settings[index(Param::softGateKnee)] = 8.0f;
    settings[index(Param::softGateHysteresis)] = 3.0f;
}

std::span<const Preset> noiseControlPresets()
{
    static constexpr std::array general { Effect::standardGate, Effect::amp, Effect::cabinet };
    static constexpr std::array gentle { Effect::softGate, Effect::amp, Effect::cabinet };
    static constexpr std::array melodic { Effect::softGate, Effect::compressor, Effect::midBoostOverdrive, Effect::amp,
                                          Effect::cabinet, Effect::digitalDelay, Effect::plateReverb };
    static constexpr std::array blues { Effect::expander, Effect::bluesOverdrive, Effect::amp, Effect::cabinet };
    static constexpr std::array rock { Effect::standardGate, Effect::bluesOverdrive, Effect::amp, Effect::cabinet };
    static constexpr std::array solo { Effect::standardGate, Effect::amp, Effect::cabinet, Effect::digitalDelay, Effect::plateReverb };
    static constexpr std::array metal { Effect::hardGate, Effect::midBoostOverdrive, Effect::amp, Effect::cabinet };
    static constexpr std::array studio { Effect::amp, Effect::cabinet, Effect::studioGate };
    static constexpr std::array adaptive { Effect::adaptiveGate, Effect::amp, Effect::cabinet };
    static constexpr std::array keyed { Effect::midBoostOverdrive, Effect::amp, Effect::keyedGate, Effect::cabinet,
                                       Effect::digitalDelay, Effect::plateReverb };
    static constexpr std::array continuous { Effect::amp, Effect::cabinet, Effect::spectralSuppressor };

    static const std::array presets {
        noiseRig("noise-general-cleanup", "General Cleanup", AmpModel::harbor, CabinetModel::bramble, general,
                 {{ Param::ampGain, 23 }}),
        noiseRig("noise-gentle-clean", "Gentle Clean Guitar", AmpModel::sterling, CabinetModel::windrow, gentle,
                 {{ Param::ampGain, 18 }, { Param::softGateThreshold, -69 }, { Param::softGateRange, 10 }}),
        noiseRig("noise-smooth-melodic", "Smooth Melodic Lead", AmpModel::orison, CabinetModel::anvil, melodic,
                 {{ Param::ampGain, 57 }, { Param::output, -7 }, { Param::digitalDelayMix, 16 }, { Param::plateMix, 15 }}),
        noiseRig("noise-long-sustain", "Long Sustain", AmpModel::orison, CabinetModel::bramble, melodic,
                 {{ Param::ampGain, 59 }, { Param::output, -8 }, { Param::softGateThreshold, -70 },
                  { Param::softGateRelease, 580 }, { Param::softGateHold, 140 }, { Param::softGateRange, 11 }}),
        noiseRig("noise-blues-dynamics", "Blues Dynamics", AmpModel::juniper, CabinetModel::bramble, blues,
                 {{ Param::expanderThreshold, -67 }, { Param::expanderRatio, 1.5f }, { Param::expanderKnee, 10 },
                  { Param::expanderRange, 12 }, { Param::ampGain, 42 }, { Param::output, -6 }}),
        noiseRig("noise-classic-rock", "Classic Rock Cleanup", AmpModel::rookwell, CabinetModel::anvil, rock,
                 {{ Param::standardGateThreshold, -58 }, { Param::ampGain, 49 }, { Param::output, -6 }}),
        noiseRig("noise-high-gain-solo", "High-Gain Solo", AmpModel::loxley, CabinetModel::foundry, solo,
                 {{ Param::standardGateThreshold, -64 }, { Param::standardGateRelease, 290 },
                  { Param::standardGateRange, 28 }, { Param::ampGain, 68 }, { Param::output, -8 }}),
        noiseRig("noise-tight-metal", "Tight Metal Rhythm", AmpModel::ironwake, CabinetModel::foundry, metal,
                 {{ Param::ampGain, 69 }, { Param::ampTight, 1 }, { Param::output, -8 }}),
        noiseRig("noise-progressive-metal", "Progressive Metal", AmpModel::strata, CabinetModel::foundry, metal,
                 {{ Param::hardGateThreshold, -51 }, { Param::hardGateHold, 25 }, { Param::hardGateRelease, 83 },
                  { Param::ampGain, 60 }, { Param::output, -8 }}),
        noiseRig("noise-studio-precision", "Studio Precision", AmpModel::sterling, CabinetModel::anvil, studio,
                 {{ Param::studioGateDetector, 1 }, { Param::studioGateThreshold, -59 },
                  { Param::studioGateAverage, 10 }, { Param::ampGain, 25 }}),
        noiseRig("noise-adaptive-room", "Adaptive Room Noise", AmpModel::harbor, CabinetModel::bramble, adaptive,
                 {{ Param::ampGain, 26 }, { Param::adaptiveGateMaximum, -52 }}),
        noiseRig("noise-keyed-high-gain", "Keyed High-Gain Cleanup", AmpModel::ironwake, CabinetModel::foundry, keyed,
                 {{ Param::ampGain, 66 }, { Param::ampTight, 1 }, { Param::output, -8 },
                  { Param::digitalDelayMix, 12 }, { Param::plateMix, 13 }}),
        noiseRig("noise-continuous-reduction", "Continuous Noise Reduction", AmpModel::marlow, CabinetModel::windrow, continuous,
                 {{ Param::ampGain, 25 }, { Param::spectralSuppressorReduction, 10 }, { Param::spectralSuppressorMix, 85 }}),
    };
    return presets;
}
} // namespace cyfrin
