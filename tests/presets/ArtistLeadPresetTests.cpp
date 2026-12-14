#include "apps/plugin/Processor.h"
#include "core/audio/OfflinePresetRender.h"
#include "features/analyzer/ToneReference.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>

namespace
{
void expect(bool condition, std::string_view id, const char* message)
{
    if (!condition)
        throw std::runtime_error(std::string(id) + " - " + message);
}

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

void verifySweetChildDynamics(const cyfrin::Wave& input, const cyfrin::Wave& probe, const cyfrin::Preset& preset)
{
    const auto renderedLevel = [&](float inputDb)
    {
        const auto gain = std::pow(10.0f, inputDb / 20.0f);
        return cyfrin::analyzeToneReference(cyfrin::renderOfflinePreset(withInputGain(input, gain), preset)).rmsDbfs;
    };
    expect(renderedLevel(8.0f) - renderedLevel(-8.0f) > 4.0, preset.id,
           "Soft and strong playing rendered at nearly the same level");
    expect(harmonicPower(withInputGain(probe, 0.163f / 0.065f), preset) > 0.0025, preset.id,
           "The moderate lead lost its drive at normal input");
    expect(harmonicPower(withInputGain(probe, 0.410f / 0.065f), preset) < 0.024, preset.id,
           "The moderate lead produced too much distortion at hot input");
}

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
    for (const auto id : { Param::input, Param::britishDrive, Param::britishLevel, Param::ampGain, Param::ampCascade })
        expect(std::abs(param(controls, id) - param(factory.values, id)) < 0.01f, factory.id,
               "The bundled lead has different drive settings from the Factory version");
}
} // namespace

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
        Song { "satriani-surfing-lead", "Joe Satriani", AmpModel::northwick, Slot::detune, Slot::tubeSaturation },
        Song { "satriani-always-with-me", "Joe Satriani", AmpModel::vesper, Slot::chorus, Slot::bluesOverdrive },
        Song { "satriani-satch-boogie", "Joe Satriani", AmpModel::northwick, Slot::roomReverb, Slot::tubeSaturation },
        Song { "satriani-love-thing", "Joe Satriani", AmpModel::northwick, Slot::digitalDelay, Slot::transparentOverdrive },
        Song { "satriani-cryin", "Joe Satriani", AmpModel::ironwake, Slot::compressor, Slot::britishDistortion },
        Song { "vai-for-the-love-of-god", "Steve Vai", AmpModel::orison, Slot::detune, Slot::britishDistortion },
        Song { "vai-tender-surrender", "Steve Vai", AmpModel::juniper, Slot::plateReverb, Slot::bluesOverdrive },
        Song { "vai-the-audience-is-listening", "Steve Vai", AmpModel::loxley, Slot::roomReverb, Slot::hardClipDistortion },
        Song { "slash-sweet-child-lead", "Slash", AmpModel::loxley, Slot::plateReverb, Slot::britishDistortion },
        Song { "slash-november-rain", "Slash", AmpModel::loxley, Slot::plateReverb, Slot::britishDistortion },
        Song { "slash-welcome-to-the-jungle", "Slash", AmpModel::loxley, Slot::digitalDelay, Slot::britishDistortion },
        Song { "satriani-satch-boogie-solo", "Joe Satriani", AmpModel::northwick, Slot::digitalDelay, Slot::tubeSaturation },
        Song { "vai-the-audience-is-listening-solo", "Steve Vai", AmpModel::loxley, Slot::digitalDelay, Slot::hardClipDistortion },
        Song { "slash-welcome-to-the-jungle-solo", "Slash", AmpModel::loxley, Slot::plateReverb, Slot::britishDistortion },
    };

    auto processor = std::make_unique<Processor>();
    const auto catalog = studioPresets();
    constexpr unsigned probeRate = 48000;
    Wave probe { probeRate, std::vector<float>(2 * probeRate), {} };
    for (std::size_t i = 0; i < probe.left.size(); ++i)
        probe.left[i] = 0.065f * static_cast<float>(std::sin(2 * std::numbers::pi * 220.0 * i / probeRate));
    for (const auto& [id, artist, amp, definingStage, driveStage] : songs)
    {
        const auto preset = std::ranges::find_if(catalog, [id](const Preset& item) { return item.id == id; });
        expect(preset != catalog.end(), id, "Missing from Factory");
        expect(preset->artist == artist, id, "Listed under a different artist");
        expect(processor->selectFactoryPreset(static_cast<std::size_t>(preset - catalog.begin())), id, "Could not load the preset");
        const auto chain = processor->routingState().chain;
        expect(chain.valid() && chain == presetRack(*preset) && processor->effectEnabled(definingStage)
                   && processor->ampModel(Slot::amp) == amp && processor->assetStatus(Slot::cabinet).cabinet == preset->cabinet,
               id, "Recall lost the rack, amp, cabinet, or song effect");
        expect(chain.contains(driveStage) && processor->effectEnabled(driveStage),
               id, "The named drive must be active on recall");
        expect(processor->activePresetProgram() == -1, id, "Occupied an existing MIDI program");
        const auto values = processor->values();
        juce::MemoryBlock saved;
        processor->getStateInformation(saved);
        expect(processor->selectFactoryPreset(0) && processor->importState(saved.getData(), static_cast<int>(saved.getSize()))
                   && processor->routingState().chain == chain && processor->values() == values,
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
        const auto minimumQuietDrive = id == "slash-sweet-child-lead" ? 0.0003 : 0.004;
        expect(harmonicPower(probe, *preset) > minimumQuietDrive, id, "The quiet lead probe lost its harmonic drive");
        if (id == "slash-sweet-child-lead")
        {
            verifySweetChildDynamics(dry, probe, *preset);
            verifyBundledSweetChild(*processor, bundledSweetChild, *preset);
        }
    }
}
