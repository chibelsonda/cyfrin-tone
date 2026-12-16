#pragma once

#include "core/graph/Rack.h"
#include "features/effects/delay/DelayTiming.h"

#include <span>

namespace cyfrin
{
/// Slots that stop receiving new input when bypassed and let an existing delay or reverb tail decay.
inline constexpr auto spilloverSlots = []
{
    constexpr std::array reverbs {
        Effect::reverb, Effect::roomReverb, Effect::plateReverb, Effect::springReverb, Effect::chamberReverb, Effect::cathedralReverb,
        Effect::ambientReverb, Effect::shimmerReverb, Effect::reverseReverb, Effect::convolutionReverb
    };
    SlotMask slots;
    const auto add = [&](Effect effect)
    {
        slots |= slotBit(primarySlot(effect)) | slotBit(duplicateSlot(effect));
    };
    for (const auto& timing : delayTimings)
        add(timing.first);
    for (const auto effect : reverbs)
        add(effect);
    return slots;
}();

inline constexpr auto convolutionSpilloverSlots = slotBit(Slot::convolutionReverb) | slotBit(Slot::convolutionReverb2);

/// Prepared algorithmic voices that can be exchanged with spare instances during a recall.
inline constexpr auto algorithmicSpilloverSlots = spilloverSlots & ~convolutionSpilloverSlots;

/// Vector slots may process the combined incoming signal and outgoing tail when their controls match.
inline constexpr auto spilloverEqSlots = slotBit(Slot::equalizer) | slotBit(Slot::equalizer2);

/// Capture the switch and native frequency (Hz), gain (dB), and Q used to match a Vector stage.
inline std::array<float, 4> spilloverEqControls(const Values& values) noexcept
{
    return { param(values, Param::eqOn), param(values, Param::eqFrequency),
             param(values, Param::eqGain), param(values, Param::eqQ) };
}

/// A common path split at its last removed stage. Retained stages before that boundary require separate outgoing voices.
struct SharedSpilloverOutput
{
    static constexpr std::size_t capacity = 2;
    SlotMask members;
    SlotMask removed;
    SlotMask forked, equalizers;
    Slot firstShared = Slot::count;
};

/// Match retained slots in output order. An approved EQ can be shared after the last removed effect.
inline SharedSpilloverOutput sharedSpilloverOutput(std::span<const Slot> outgoing, SlotMask outgoingMembers,
                                                  std::span<const Slot> incoming, SlotMask incomingMembers,
                                                  SlotMask equalizers = {}) noexcept
{
    SharedSpilloverOutput result;
    std::size_t retained = 0, removed = 0;
    auto next = incoming.rbegin();
    for (auto previous = outgoing.rbegin(); previous != outgoing.rend(); ++previous)
    {
        const auto slot = *previous;
        const auto stage = index(slot);
        if (!outgoingMembers.test(stage))
            continue;
        const auto sharedEq = equalizers.test(stage);
        if (!spilloverSlots.test(stage) && (!sharedEq || removed != 0 || !incomingMembers.test(stage)))
            return {};
        if (!incomingMembers.test(stage))
        {
            if (++removed > SharedSpilloverOutput::capacity)
                return {};
            result.removed |= slotBit(slot);
            continue;
        }
        if (!sharedEq && ++retained > SharedSpilloverOutput::capacity)
            return {};
        while (next != incoming.rend() && !incomingMembers.test(index(*next)))
            ++next;
        if (next == incoming.rend() || *next != slot)
            return {};
        ++next;
        result.members |= slotBit(slot);
        if (sharedEq)
            result.equalizers |= slotBit(slot);
        if (removed != 0)
            result.forked |= slotBit(slot);
        else
            result.firstShared = slot;
    }
    return result.members != 0 ? result : SharedSpilloverOutput {};
}

/// Match the serial time-effect suffix after the last installed stage that can only process the live signal.
inline SharedSpilloverOutput serialSpilloverOutput(std::span<const Slot> outgoing, SlotMask outgoingMembers,
                                                  std::span<const Slot> incoming, SlotMask incomingMembers,
                                                  SlotMask equalizers = {}) noexcept
{
    auto first = outgoing.size();
    bool foundRemoval = false;
    while (first > 0)
    {
        const auto stage = index(outgoing[first - 1]);
        if (outgoingMembers.test(stage))
        {
            if (!spilloverSlots.test(stage) && (foundRemoval || !equalizers.test(stage)))
                break;
            foundRemoval |= !incomingMembers.test(stage);
        }
        --first;
    }
    // Earlier stages cannot be fed by this suffix. Unlike a branch return, its signal starts after that boundary.
    return sharedSpilloverOutput(outgoing.subspan(first), outgoingMembers, incoming, incomingMembers, equalizers);
}
} // namespace cyfrin
