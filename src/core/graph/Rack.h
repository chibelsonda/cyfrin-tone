#pragma once

#include "core/parameters/Preset.h"

#include <cstdint>
#include <limits>

namespace cyfrin
{
enum class Slot : unsigned
{
    gate, compressor, drive, amp, cabinet, equalizer, delay, reverb,
    gate2, compressor2, drive2, equalizer2, delay2, reverb2, amp2, cabinet2, chorus, chorus2, flanger, flanger2,
    phaser, phaser2, tremolo, tremolo2, harmonicTremolo, harmonicTremolo2, vibrato, vibrato2, rotary, rotary2,
    vibe, vibe2, autoPan, autoPan2, bucketBrigade, bucketBrigade2, tapeEcho, tapeEcho2, pingPong, pingPong2, count
};

constexpr auto slotCount = static_cast<std::size_t>(Slot::count);
constexpr auto pedalCopySlotCount = static_cast<std::size_t>(Slot::amp2);
constexpr auto dualRigSlotCount = static_cast<std::size_t>(Slot::chorus);
constexpr auto chorusSlotCount = static_cast<std::size_t>(Slot::flanger);
constexpr auto flangerSlotCount = static_cast<std::size_t>(Slot::phaser);
constexpr auto phaserSlotCount = static_cast<std::size_t>(Slot::tremolo);
constexpr auto tremoloSlotCount = static_cast<std::size_t>(Slot::harmonicTremolo);
constexpr auto harmonicTremoloSlotCount = static_cast<std::size_t>(Slot::vibrato);
constexpr auto vibratoSlotCount = static_cast<std::size_t>(Slot::rotary);
constexpr auto rotarySlotCount = static_cast<std::size_t>(Slot::vibe);
constexpr auto vibeSlotCount = static_cast<std::size_t>(Slot::autoPan);
constexpr auto autoPanSlotCount = static_cast<std::size_t>(Slot::bucketBrigade);
constexpr auto bucketBrigadeSlotCount = static_cast<std::size_t>(Slot::tapeEcho);
constexpr auto tapeEchoSlotCount = static_cast<std::size_t>(Slot::pingPong);
constexpr std::size_t bankCount = 2;
using RackOrder = std::array<Slot, slotCount>;
using SlotMask = std::uint64_t;
static_assert(slotCount < std::numeric_limits<SlotMask>::digits);

constexpr SlotMask slotMaskFor(std::size_t slots) noexcept
{
    return (SlotMask { 1 } << slots) - 1;
}

constexpr auto index(Slot slot) noexcept { return static_cast<std::size_t>(slot); }
constexpr auto slotBit(Slot slot) noexcept
{
    return index(slot) < slotCount ? SlotMask { 1 } << index(slot) : 0;
}
struct EffectSlots { Slot primary, duplicate; };

// Effect order and rack IDs are both persisted. Append new entries to keep existing IDs stable.
inline constexpr std::array slotsByEffect {
    EffectSlots { Slot::gate, Slot::gate2 }, EffectSlots { Slot::compressor, Slot::compressor2 },
    EffectSlots { Slot::drive, Slot::drive2 }, EffectSlots { Slot::amp, Slot::amp2 },
    EffectSlots { Slot::cabinet, Slot::cabinet2 }, EffectSlots { Slot::equalizer, Slot::equalizer2 },
    EffectSlots { Slot::delay, Slot::delay2 }, EffectSlots { Slot::reverb, Slot::reverb2 },
    EffectSlots { Slot::chorus, Slot::chorus2 }, EffectSlots { Slot::flanger, Slot::flanger2 },
    EffectSlots { Slot::phaser, Slot::phaser2 }, EffectSlots { Slot::tremolo, Slot::tremolo2 },
    EffectSlots { Slot::harmonicTremolo, Slot::harmonicTremolo2 }, EffectSlots { Slot::vibrato, Slot::vibrato2 },
    EffectSlots { Slot::rotary, Slot::rotary2 }, EffectSlots { Slot::vibe, Slot::vibe2 },
    EffectSlots { Slot::autoPan, Slot::autoPan2 }, EffectSlots { Slot::bucketBrigade, Slot::bucketBrigade2 },
    EffectSlots { Slot::tapeEcho, Slot::tapeEcho2 }, EffectSlots { Slot::pingPong, Slot::pingPong2 }
};
static_assert(slotsByEffect.size() == effectCount && slotCount == bankCount * effectCount);

constexpr Slot primarySlot(Effect effect) noexcept
{
    const auto id = static_cast<std::size_t>(effect);
    return id < effectCount ? slotsByEffect[id].primary : Slot::count;
}

constexpr Slot duplicateSlot(Effect effect) noexcept
{
    const auto id = static_cast<std::size_t>(effect);
    return id < effectCount ? slotsByEffect[id].duplicate : Slot::count;
}

inline constexpr auto primarySlotMask = []
{
    SlotMask mask = 0;
    for (auto slots : slotsByEffect)
        mask |= slotBit(slots.primary);
    return mask;
}();

inline constexpr auto effectsBySlot = []
{
    std::array<Effect, slotCount> effects {};
    effects.fill(Effect::count);
    for (std::size_t i = 0; i < effectCount; ++i)
        effects[index(slotsByEffect[i].primary)] = effects[index(slotsByEffect[i].duplicate)] = static_cast<Effect>(i);
    return effects;
}();

constexpr bool isDuplicate(Slot slot) noexcept
{
    return index(slot) < slotCount && (slotBit(slot) & primarySlotMask) == 0;
}
constexpr std::size_t bankOf(Slot slot) noexcept { return isDuplicate(slot) ? 1u : 0u; }
constexpr Effect effectOf(Slot slot) noexcept
{
    return index(slot) < slotCount ? effectsBySlot[index(slot)] : Effect::count;
}

constexpr RackOrder rackOrder(const Order& base) noexcept
{
    RackOrder order {};
    for (std::size_t i = 0; i < slotCount; ++i)
        order[i] = static_cast<Slot>(i);
    for (std::size_t i = 0; i < effectCount; ++i)
        order[index(slotsByEffect[i].primary)] = primarySlot(base[i]);
    return order;
}

inline constexpr RackOrder defaultRackOrder = rackOrder(serialOrder);
inline constexpr SlotMask allSlots = slotMaskFor(slotCount);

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
