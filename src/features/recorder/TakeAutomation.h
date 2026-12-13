#pragma once

#include "core/audio/Tempo.h"
#include "core/graph/SignalRouting.h"
#include "features/cabinets/CabinetModel.h"

#include <juce_core/juce_core.h>

#include <span>
#include <vector>

namespace cyfrin
{
struct TakeAutomationEvent
{
    int frame;
    int parameter;
    float value;
    bool duplicate;
};

struct TakeRoutingEvent
{
    int frame = 0;
    RackChain chain;
    SlotMask removals;
    double tempo = defaultTempo;
    bool bypass = false;
};

inline constexpr std::array takeAssetSlots { Slot::amp, Slot::cabinet, Slot::convolutionReverb,
                                             Slot::amp2, Slot::cabinet2, Slot::convolutionReverb2 };
struct TakeAssetEvent
{
    int frame = 0;
    Slot slot = Slot::amp;
    juce::File source;
    CabinetVoicing cabinet;
    juce::int64 sourceBytes = 0;
    juce::Time sourceModified;
    bool sourceMatches() const;
};

inline constexpr std::size_t maximumTakeAutomationEvents = 32768;
inline constexpr std::size_t maximumTakeRoutingEvents = 512;
inline constexpr std::size_t maximumTakeAssetEvents = 128;
juce::Result writeTakeAutomation(const juce::File& file, std::span<const TakeAutomationEvent> events,
                                std::span<const TakeRoutingEvent> routing = {}, std::span<const TakeAssetEvent> assets = {});
juce::Result readTakeAutomation(const juce::File& file, std::int64_t frames, std::vector<TakeAutomationEvent>& events,
                                std::vector<TakeRoutingEvent>* routing = nullptr, std::vector<TakeAssetEvent>* assets = nullptr);
} // namespace cyfrin
