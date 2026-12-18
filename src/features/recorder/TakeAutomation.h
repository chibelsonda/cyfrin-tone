#pragma once

#include "core/audio/Tempo.h"
#include "core/graph/SignalRouting.h"
#include "features/cabinets/CabinetModel.h"
#include "features/neural-modeling/NamA2Size.h"

#include <juce_core/juce_core.h>

#include <span>
#include <vector>

namespace cyfrin
{
/// Recorded parameter snapshot and sample-frame position for offline reamp.
struct TakeAutomationEvent
{
    int frame;
    int parameter;
    float value;
    bool duplicate;
};

/// Recorded routing change and any preset spillover at a sample-frame position in the take.
struct TakeRoutingEvent
{
    int frame = 0;
    RackChain chain;
    SlotMask removals;
    double tempo = defaultTempo;
    bool bypass = false;
    bool presetRecall = false;
    SlotMask spilloverRemovals;
    /// Slots removed or reset more than once before the callback saw the latest route.
    SlotMask repeatedRemovals;
    /// Retained EQ slots approved for this recall. Older take events default to an empty mask.
    SlotMask spilloverEq {};
};

inline constexpr std::array takeAssetSlots { Slot::amp, Slot::cabinet, Slot::convolutionReverb,
                                             Slot::amp2, Slot::cabinet2, Slot::convolutionReverb2,
                                             Slot::amp3, Slot::cabinet3, Slot::amp4, Slot::cabinet4 };
/// Recorded external asset change on the take's sample timeline.
struct TakeAssetEvent
{
    int frame = 0;
    Slot slot = Slot::amp;
    juce::File source;
    CabinetVoicing cabinet;
    juce::int64 sourceBytes = 0;
    juce::Time sourceModified;
    NamA2Size a2Size = NamA2Size::standard;
    bool packaged = false;
    /// Verify the original file identity or packaged content hash before an offline render.
    bool sourceMatches() const;
};

inline constexpr std::size_t maximumTakeAutomationEvents = 32768;
inline constexpr std::size_t maximumTakeRoutingEvents = 512;
inline constexpr std::size_t maximumTakeAssetEvents = 128;
/// Persist the recorded control, route, and asset changes in the take folder.
/// A recall with a shared EQ appends its slot mask to the routing event.
/// Set @p packaged to encode hash-named references inside the take's assets directory.
juce::Result writeTakeAutomation(const juce::File& file, std::span<const TakeAutomationEvent> events,
                                std::span<const TakeRoutingEvent> routing = {}, std::span<const TakeAssetEvent> assets = {},
                                bool packaged = false);
/// Load automation and optional routing or asset lists. Older routing events contain no shared EQ slots.
juce::Result readTakeAutomation(const juce::File& file, std::int64_t frames, std::vector<TakeAutomationEvent>& events,
                                std::vector<TakeRoutingEvent>* routing = nullptr, std::vector<TakeAssetEvent>* assets = nullptr);
} // namespace cyfrin
