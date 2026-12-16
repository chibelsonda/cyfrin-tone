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

/// A common path split at its last removed stage. Retained stages before that boundary require separate outgoing voices.
struct SharedSpilloverOutput
{
    static constexpr std::size_t capacity = 2;
    SlotMask members;
    SlotMask removed;
    SlotMask forked;
    Slot firstShared = Slot::count;
};

/// Match the retained slots in output order and identify which must be duplicated for the outgoing return.
inline SharedSpilloverOutput sharedSpilloverOutput(std::span<const Slot> outgoing, SlotMask outgoingMembers,
                                                  std::span<const Slot> incoming, SlotMask incomingMembers) noexcept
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
        if (!spilloverSlots.test(stage))
            return {};
        if (!incomingMembers.test(stage))
        {
            if (++removed > SharedSpilloverOutput::capacity)
                return {};
            result.removed |= slotBit(slot);
            continue;
        }
        if (++retained > SharedSpilloverOutput::capacity)
            return {};
        while (next != incoming.rend() && !incomingMembers.test(index(*next)))
            ++next;
        if (next == incoming.rend() || *next != slot)
            return {};
        ++next;
        result.members |= slotBit(slot);
        if (removed != 0)
            result.forked |= slotBit(slot);
        else
            result.firstShared = slot;
    }
    return retained != 0 ? result : SharedSpilloverOutput {};
}

/// Match the serial time-effect suffix after the last installed stage that can only process the live signal.
inline SharedSpilloverOutput serialSpilloverOutput(std::span<const Slot> outgoing, SlotMask outgoingMembers,
                                                  std::span<const Slot> incoming, SlotMask incomingMembers) noexcept
{
    auto first = outgoing.size();
    while (first > 0)
    {
        const auto stage = index(outgoing[first - 1]);
        if (outgoingMembers.test(stage) && !spilloverSlots.test(stage))
            break;
        --first;
    }
    // Earlier stages cannot be fed by this suffix. Unlike a branch return, its signal starts after that boundary.
    return sharedSpilloverOutput(outgoing.subspan(first), outgoingMembers, incoming, incomingMembers);
}
} // namespace cyfrin
