#include "apps/plugin/Processor.h"
#include "core/audio/OfflinePresetRender.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace
{
void expect(bool condition, std::string_view id, const char* message)
{
    if (!condition)
        throw std::runtime_error(std::string(id) + " - " + message);
}
} // namespace

void runArtistLeadPresetTests(const cyfrin::Wave& dry)
{
    using namespace cyfrin;
    struct Song
    {
        std::string_view id;
        std::string_view artist;
        AmpModel amp;
        Slot definingStage;
    };
    constexpr std::array songs {
        Song { "satriani-surfing-lead", "Joe Satriani", AmpModel::northwick, Slot::tubeSaturation },
        Song { "satriani-always-with-me", "Joe Satriani", AmpModel::vesper, Slot::chorus },
        Song { "satriani-satch-boogie", "Joe Satriani", AmpModel::northwick, Slot::roomReverb },
        Song { "vai-for-the-love-of-god", "Steve Vai", AmpModel::orison, Slot::detune },
        Song { "vai-tender-surrender", "Steve Vai", AmpModel::juniper, Slot::transparentOverdrive },
        Song { "vai-the-audience-is-listening", "Steve Vai", AmpModel::loxley, Slot::hardClipDistortion },
        Song { "slash-sweet-child-lead", "Slash", AmpModel::loxley, Slot::britishDistortion },
        Song { "slash-november-rain", "Slash", AmpModel::loxley, Slot::plateReverb },
        Song { "slash-welcome-to-the-jungle", "Slash", AmpModel::loxley, Slot::digitalDelay },
    };

    auto processor = std::make_unique<Processor>();
    const auto catalog = studioPresets();
    for (const auto& [id, artist, amp, definingStage] : songs)
    {
        const auto preset = std::ranges::find_if(catalog, [id](const Preset& item) { return item.id == id; });
        expect(preset != catalog.end(), id, "Missing from Factory");
        expect(preset->artist == artist, id, "Listed under a different artist");
        expect(processor->selectFactoryPreset(static_cast<std::size_t>(preset - catalog.begin())), id, "Could not load the preset");
        const auto chain = processor->routingState().chain;
        expect(chain.valid() && chain == presetRack(*preset) && processor->effectEnabled(definingStage)
                   && processor->ampModel(Slot::amp) == amp && processor->assetStatus(Slot::cabinet).cabinet == preset->cabinet,
               id, "Recall lost the rack, amp, cabinet, or song effect");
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
    }
}
