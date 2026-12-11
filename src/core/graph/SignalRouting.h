#pragma once

#include "core/graph/Rack.h"
#include "core/graph/ParallelSection.h"
#include "core/realtime/RealtimeSnapshot.h"

#include <mutex>

namespace cyfrin
{
using EffectMask = unsigned;

constexpr EffectMask effectBit(Effect effect) noexcept
{
    const auto position = static_cast<unsigned>(effect);
    return position < effectCount ? 1u << position : 0u;
}

inline constexpr EffectMask allEffects = (1u << effectCount) - 1u;
inline constexpr EffectMask studioEffects = effectBit(Effect::drive) | effectBit(Effect::amp) | effectBit(Effect::cabinet);

struct RackChain
{
    RackOrder order = defaultRackOrder;
    SlotMask included = studioEffects;
    ParallelSection parallel;

    RackChain() = default;
    RackChain(const RackOrder& routing, SlotMask members, ParallelSection section = {}) noexcept
        : order(routing), included(members), parallel(section) {}
    RackChain(const Order& legacy, EffectMask members) noexcept : RackChain(rackOrder(legacy), members) {}

    bool contains(Slot slot) const noexcept { return (included & slotBit(slot)) != 0; }
    bool contains(Effect effect) const noexcept { return contains(primarySlot(effect)); }
    std::size_t visiblePosition(Slot slot) const noexcept;
    ParallelSection renderSection() const noexcept;
    bool valid() const noexcept;
    Values renderValues(Values values, bool duplicates = false) const noexcept;
    bool operator==(const RackChain&) const = default;
};

class SignalRouting final
{
public:
    enum class Placement { before, after };

    struct State
    {
        RackChain chain;
        bool canUndo;
        bool canRedo;
    };

    RackChain audioChain() noexcept { return liveChain.read(); }
    State state() const;
    void restore(const RackChain& chain);
    bool move(Slot source, Slot target);
    bool insert(Slot slot, Slot anchor = Slot::count, Placement placement = Placement::after);
    bool remove(Slot slot);
    bool replace(Slot source, Slot target);
    bool splitBefore(Slot slot);
    bool makeSerial();
    bool moveToSection(Slot slot, ChainSection section);
    bool undo();
    bool redo();

    // The preset format uses one three-bit effect ID per slot.
    static unsigned encode(const Order& order) noexcept;
    static Order decode(unsigned bits) noexcept;
    static std::uint64_t encodeRack(const RackOrder& order) noexcept;
    static RackOrder decodeRack(std::uint64_t bits, std::size_t encodedSlots = slotCount) noexcept;

private:
    void commit(const RackChain& chain);
    static constexpr std::size_t historyCapacity = 33;
    RealtimeSnapshot<RackChain> liveChain;
    mutable std::mutex mutex;
    std::array<RackChain, historyCapacity> history {};
    std::size_t cursor = 0, historySize = 1;
};
} // namespace cyfrin
