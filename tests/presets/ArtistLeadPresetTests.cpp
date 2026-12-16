#include "apps/plugin/Processor.h"
#include "core/audio/OfflinePresetRender.h"
#include "features/analyzer/ToneReference.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
void expect(bool condition, std::string_view id, const char* message)
{
    if (!condition)
        throw std::runtime_error(std::string(id) + " - " + message);
}

/// Measure the driven rack's harmonic-to-fundamental power ratio without modulation or time effects.
double harmonicPower(const cyfrin::Wave& input, cyfrin::Preset preset)
{
    using namespace cyfrin;
    for (const auto control : { Param::chorusOn, Param::detuneOn, Param::delayOn, Param::digitalDelayOn,
                                Param::reverbOn, Param::plateOn, Param::roomOn })
        preset.values[index(control)] = 0.0f;
    const auto audio = renderOfflinePreset(input, preset);
    const auto levels = analyzeToneReferenceRange(audio, 1.0, 2.0).harmonics.levels();
    expect(levels.has_value(), preset.id, "The lead probe lost its fundamental");
    return std::pow(10.0, 0.1 * levels->evenDb) + std::pow(10.0, 0.1 * levels->oddDb);
}

cyfrin::Wave withInputGain(cyfrin::Wave audio, float gain)
{
    for (auto* channel : { &audio.left, &audio.right })
        for (auto& sample : *channel)
            sample *= gain;
    return audio;
}

/// Send a 16 dB DI level swing through each rig to catch gain staging that flattens picking dynamics.
void verifyInputDynamics(const cyfrin::Wave& input, const cyfrin::Preset& preset, double minimumSpreadDb)
{
    const auto measure = [&](float inputDb)
    {
        const auto gain = std::pow(10.0f, inputDb / 20.0f);
        return cyfrin::analyzeToneReference(cyfrin::renderOfflinePreset(withInputGain(input, gain), preset));
    };
    const auto soft = measure(-8.0f);
    const auto hot = measure(8.0f);
    expect(hot.rmsDbfs - soft.rmsDbfs > minimumSpreadDb, preset.id,
           "Soft and strong playing rendered at nearly the same level");
    expect(hot.peakDbfs < -5.0, preset.id, "The hot DI lost output headroom");
}

/// Keep the solo's distortion audible at nominal input and check its stereo decay after the phrase.
void verifySweetChildVoicing(const cyfrin::Wave& dry, const cyfrin::Wave& probe, const cyfrin::Preset& preset)
{
    using namespace cyfrin;
    expect(harmonicPower(probe, preset) > 0.012, preset.id, "The solo lost its driven lead character at nominal input");
    expect(harmonicPower(withInputGain(probe, 0.410f / 0.163f), preset) < 0.063, preset.id,
           "The hotter solo input produced too much distortion");

    const auto audio = renderOfflinePreset(dry, preset, {}, 2 * dry.rate);
    const auto endOfPhrase = static_cast<double>(dry.left.size()) / dry.rate;
    const auto phrase = analyzeToneReferenceRange(audio, 0.0, endOfPhrase);
    const auto tail = analyzeToneReferenceRange(audio, endOfPhrase, endOfPhrase + 1.9);
    expect(tail.rmsDbfs > phrase.rmsDbfs - 42.0 && tail.sideEnergyFraction > 0.1, preset.id,
           "The stereo plate decay became too quiet after the solo phrase");
}

/// Check that the bundled file shares the Factory tone settings with its own cabinet and microphone.
void verifyBundledSweetChild(cyfrin::Processor& processor, const juce::File& file, const cyfrin::Preset& factory)
{
    using namespace cyfrin;
    expect(processor.importPresetFile(file), factory.id, "Could not import the bundled Sweet Child Lead file");
    const auto cabinet = processor.assetStatus(Slot::cabinet);
    expect(cabinet.cabinet == CabinetModel::foundry && cabinet.microphone == CabinetMicrophone::coilD1
           && processor.ampModel(Slot::amp) == AmpModel::loxley && processor.effectEnabled(Slot::britishDistortion)
           && processor.effectEnabled(Slot::plateReverb) && !processor.effectEnabled(Slot::wah),
           factory.id, "The bundled lead lost its cabinet microphone or song effects");
    const auto controls = processor.values();
    for (const auto id : { Param::input, Param::britishDrive, Param::britishLevel, Param::ampGain, Param::ampMiddle,
                           Param::ampFocus, Param::ampCascade, Param::cabHighCut, Param::platePreDelay, Param::plateDecay,
                           Param::plateDamping, Param::plateLowCut, Param::plateHighCut, Param::plateWidth, Param::plateMix })
        expect(std::abs(param(controls, id) - param(factory.values, id)) < 0.01f, factory.id,
               "The bundled lead has different drive or plate settings from the Factory version");
}

/// Check the factory wah scenes also survive a saved state and leave unassigned switches alone.
void verifySweetChildScenes(cyfrin::Processor& processor, std::string_view id)
{
    using namespace cyfrin;
    expect(!processor.effectEnabled(Slot::wah), id, "Restoring the opening solo must leave the wah bypassed");
    processor.setEffectEnabled(Slot::plateReverb, false);
    expect(processor.recallLiveScene(1) && processor.effectEnabled(Slot::wah)
               && !processor.effectEnabled(Slot::plateReverb), id, "Scene B must only enable the wah");
    expect(processor.recallLiveScene(0) && !processor.effectEnabled(Slot::wah), id, "Scene A must bypass the wah");
}

/// Measure the first intro repeat relative to the direct cabinet peak at 48 kHz.
void verifyJungleIntroTiming(const cyfrin::Preset& preset)
{
    using namespace cyfrin;
    constexpr unsigned rate = 48000;
    Wave impulse { rate, std::vector<float>(rate), {} };
    impulse.left[rate / 2] = 0.45f;
    const auto audio = renderOfflinePreset(std::move(impulse), preset);
    const auto peak = [&](std::size_t begin, std::size_t end)
    {
        const std::span window { audio.left.data() + begin, end - begin };
        return *std::ranges::max_element(window, {}, [](float sample) { return std::abs(sample); });
    };
    const auto direct = peak(24000, 24240);
    constexpr std::size_t delay = 318 * rate / 1000;
    const auto repeat = peak(24000 + delay, 24240 + delay);
    const auto before = peak(24000 + delay - 240, 24000 + delay);
    expect(std::abs(repeat) > 0.4f * std::abs(direct) && std::abs(before) < 0.01f * std::abs(repeat), preset.id,
           "The original intro must have a prominent 318 ms repeat");
}
} // namespace

/// Verify artist rack recall, cabinet voicing, scene persistence and gain response with a recorded guitar DI.
void runArtistLeadPresetTests(const cyfrin::Wave& dry, const juce::File& bundledSweetChild)
{
    using namespace cyfrin;
    struct Song
    {
        std::string_view id;
        std::string_view artist;
        AmpModel amp;
        Slot definingStage;
        Slot driveStage;
    };
    constexpr std::array songs {
        Song { "satriani-surfing-lead", "Joe Satriani", AmpModel::sterling, Slot::detune, Slot::hardClipDistortion },
        Song { "satriani-always-with-me", "Joe Satriani", AmpModel::vesper, Slot::chorus, Slot::bluesOverdrive },
        Song { "satriani-satch-boogie", "Joe Satriani", AmpModel::northwick, Slot::roomReverb, Slot::hardClipDistortion },
        Song { "satriani-love-thing", "Joe Satriani", AmpModel::northwick, Slot::digitalDelay, Slot::transparentOverdrive },
        Song { "satriani-cryin", "Joe Satriani", AmpModel::sterling, Slot::compressor, Slot::britishDistortion },
        Song { "vai-for-the-love-of-god", "Steve Vai", AmpModel::orison, Slot::detune, Slot::britishDistortion },
        Song { "vai-tender-surrender", "Steve Vai", AmpModel::juniper, Slot::plateReverb, Slot::bluesOverdrive },
        Song { "vai-the-audience-is-listening", "Steve Vai", AmpModel::fieldnote, Slot::roomReverb, Slot::hardClipDistortion },
        Song { "slash-sweet-child-lead", "Slash", AmpModel::loxley, Slot::plateReverb, Slot::britishDistortion },
        Song { "slash-november-rain", "Slash", AmpModel::loxley, Slot::plateReverb, Slot::amp },
        Song { "slash-welcome-to-the-jungle", "Slash", AmpModel::loxley, Slot::digitalDelay, Slot::britishDistortion },
        Song { "satriani-satch-boogie-solo", "Joe Satriani", AmpModel::northwick, Slot::digitalDelay, Slot::hardClipDistortion },
        Song { "vai-the-audience-is-listening-solo", "Steve Vai", AmpModel::loxley, Slot::digitalDelay, Slot::hardClipDistortion },
        Song { "slash-welcome-to-the-jungle-solo", "Slash", AmpModel::loxley, Slot::roomReverb, Slot::britishDistortion },
    };

    auto processor = std::make_unique<Processor>();
    const auto catalog = studioPresets();
    constexpr unsigned probeRate = 48000;
    Wave probe { probeRate, std::vector<float>(2 * probeRate), {} };
    for (std::size_t i = 0; i < probe.left.size(); ++i)
        probe.left[i] = 0.163f * static_cast<float>(std::sin(2 * std::numbers::pi * 220.0 * i / probeRate));
    for (const auto& [id, artist, amp, definingStage, driveStage] : songs)
    {
        const auto preset = std::ranges::find_if(catalog, [id](const Preset& item) { return item.id == id; });
        expect(preset != catalog.end(), id, "Missing from Factory");
        expect(preset->artist == artist, id, "Listed under a different artist");
        expect(processor->selectFactoryPreset(static_cast<std::size_t>(preset - catalog.begin())), id, "Could not load the preset");
        const auto chain = processor->routingState().chain;
        const auto cabinet = processor->assetStatus(Slot::cabinet);
        expect(chain.valid() && chain == presetRack(*preset) && processor->effectEnabled(definingStage)
                   && processor->ampModel(Slot::amp) == amp && cabinet.cabinet == preset->cabinet
                   && cabinet.microphone == preset->microphone,
               id, "Recall lost the rack, amp, cabinet, or song effect");
        expect(chain.contains(driveStage) && processor->effectEnabled(driveStage),
               id, "The named drive must be active on recall");
        expect(processor->activePresetProgram() == -1, id, "Occupied an existing MIDI program");
        const auto sweetChild = id == "slash-sweet-child-lead";
        if (sweetChild)
            expect(processor->liveScenes().selected == 0 && !processor->effectEnabled(Slot::wah), id,
                   "Factory recall must start on the opening solo with the wah bypassed");
        const auto values = processor->values();
        juce::MemoryBlock saved;
        processor->getStateInformation(saved);
        expect(processor->selectFactoryPreset(0) && processor->importState(saved.getData(), static_cast<int>(saved.getSize()))
                   && processor->routingState().chain == chain && processor->values() == values
                   && processor->assetStatus(Slot::cabinet).microphone == preset->microphone,
               id, "The recalled preset did not survive a state round trip");

        const auto audio = renderOfflinePreset(dry, *preset);
        float peak = 0.0f;
        for (const auto* channel : { &audio.left, &audio.right })
            for (const auto sample : *channel)
            {
                expect(std::isfinite(sample), id, "Produced a non-finite sample");
                peak = std::max(peak, std::abs(sample));
            }
        expect(peak > 0.05f && peak < 0.85f, id, "Expected audible output with headroom on the reference DI");
        // Rivet leaves room for a lightly picked note to pass before its harder clipping engages.
        const auto minimumDrive = driveStage == Slot::hardClipDistortion ? 0.001 : 0.0025;
        expect(harmonicPower(probe, *preset) > minimumDrive, id, "The nominal lead probe lost its harmonic drive");
        verifyInputDynamics(dry, *preset, sweetChild ? 4.0 : 3.0);
        if (sweetChild)
        {
            verifySweetChildVoicing(dry, probe, *preset);
            verifySweetChildScenes(*processor, id);
            verifyBundledSweetChild(*processor, bundledSweetChild, *preset);
        }
        if (id == "slash-welcome-to-the-jungle")
            verifyJungleIntroTiming(*preset);
    }
}
