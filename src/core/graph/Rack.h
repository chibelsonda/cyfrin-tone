#pragma once

#include "core/parameters/Preset.h"

#include <cstdint>

namespace cyfrin
{
enum class Slot : unsigned
{
    gate, compressor, drive, amp, cabinet, equalizer, delay, reverb,
    gate2, compressor2, drive2, equalizer2, delay2, reverb2, amp2, cabinet2, count
};

constexpr auto slotCount = static_cast<std::size_t>(Slot::count);
constexpr auto pedalCopySlotCount = static_cast<std::size_t>(Slot::amp2);
constexpr std::size_t bankCount = 2;
using RackOrder = std::array<Slot, slotCount>;
using SlotMask = unsigned;

constexpr auto index(Slot slot) noexcept { return static_cast<std::size_t>(slot); }
constexpr auto primarySlot(Effect effect) noexcept
{
    return static_cast<std::size_t>(effect) < effectCount ? static_cast<Slot>(effect) : Slot::count;
}
constexpr auto slotBit(Slot slot) noexcept
{
    return index(slot) < slotCount ? 1u << index(slot) : 0u;
}
constexpr bool isDuplicate(Slot slot) noexcept
{
    return index(slot) >= effectCount && index(slot) < slotCount;
}

inline constexpr std::array duplicateTypes {
    Effect::gate, Effect::compressor, Effect::drive, Effect::equalizer, Effect::delay, Effect::reverb,
    Effect::amp, Effect::cabinet
};
static_assert(effectCount + duplicateTypes.size() == slotCount);

constexpr std::size_t bankOf(Slot slot) noexcept { return isDuplicate(slot) ? 1u : 0u; }

constexpr Effect effectOf(Slot slot) noexcept
{
    if (isDuplicate(slot))
        return duplicateTypes[index(slot) - effectCount];
    return index(slot) < effectCount ? static_cast<Effect>(slot) : Effect::count;
}

constexpr Slot duplicateSlot(Effect effect) noexcept
{
    for (std::size_t i = 0; i < duplicateTypes.size(); ++i)
        if (duplicateTypes[i] == effect)
            return static_cast<Slot>(i + effectCount);
    return Slot::count;
}

constexpr RackOrder rackOrder(const Order& base) noexcept
{
    RackOrder order {};
    for (std::size_t i = 0; i < effectCount; ++i)
        order[i] = primarySlot(base[i]);
    for (auto i = effectCount; i < slotCount; ++i)
        order[i] = static_cast<Slot>(i);
    return order;
}

inline constexpr RackOrder defaultRackOrder = rackOrder(serialOrder);
inline constexpr SlotMask allSlots = (1u << slotCount) - 1u;

constexpr bool isValid(const RackOrder& order) noexcept
{
    SlotMask seen = 0;
    for (const auto slot : order)
    {
        const auto bit = slotBit(slot);
        if (bit == 0 || (seen & bit) != 0)
            return false;
        seen |= bit;
    }
    return true;
}
} // namespace cyfrin
