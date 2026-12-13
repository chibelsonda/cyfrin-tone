#pragma once

#include "core/graph/Rack.h"
#include "core/graph/ParallelSection.h"
#include "core/realtime/RealtimeSnapshot.h"

#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace cyfrin
{
inline constexpr auto legacyEffectCount = index(Slot::gate2);
inline constexpr SlotMask legacyEffectMask = slotMaskFor(legacyEffectCount);
inline constexpr SlotMask studioEffects = slotBit(Slot::drive) | slotBit(Slot::amp) | slotBit(Slot::cabinet);

struct RackChain
{
    RackOrder order = defaultRackOrder;
    SlotMask included = studioEffects;
    ParallelSection parallel;

    RackChain() = default;
    RackChain(const RackOrder& routing, SlotMask members, ParallelSection section = {}) noexcept
        : order(routing), included(members), parallel(section) {}
    RackChain(const Order& legacy, SlotMask members) noexcept : RackChain(rackOrder(legacy), members) {}

    bool contains(Slot slot) const noexcept { return included.test(index(slot)); }
    bool contains(Effect effect) const noexcept { return contains(primarySlot(effect)); }
    std::size_t visiblePosition(Slot slot) const noexcept;
    ParallelSection renderSection() const noexcept;
    bool valid() const noexcept;
    Values renderValues(Values values, bool duplicates = false) const noexcept;
    bool operator==(const RackChain&) const = default;
};

struct RackPlayback
{
    RackChain chain;
    // Tracks removals even when the audio thread skips an intermediate rack edit.
    std::array<unsigned, slotCount> removalRevisions {};
};

RackChain presetRack(const Preset& preset) noexcept;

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

    RackPlayback audioPlayback() noexcept { return livePlayback.read(); }
    RackChain audioChain() noexcept { return audioPlayback().chain; }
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

    static std::string encodeRack(const RackOrder& order, std::size_t encodedSlots = slotCount);
    static std::optional<RackOrder> decodeRack(std::string_view text, std::size_t encodedSlots = slotCount) noexcept;
    static std::optional<RackOrder> decodeLegacyRack(std::string_view text, std::size_t encodedSlots) noexcept;
    static std::string encodeMembership(SlotMask mask);
    static std::optional<SlotMask> decodeMembership(std::string_view text, SlotMask supportedSlots) noexcept;
    static Order decodeLegacyOrder(unsigned bits) noexcept;
    static RackOrder decodeLegacyRack(std::uint64_t bits, std::size_t encodedSlots) noexcept;

private:
    void commit(const RackChain& chain);
    void publish(const RackChain& chain) noexcept;
    static constexpr std::size_t historyCapacity = 33;
    RealtimeSnapshot<RackPlayback> livePlayback;
    RackPlayback publishedPlayback;
    mutable std::mutex mutex;
    std::array<RackChain, historyCapacity> history {};
    std::size_t cursor = 0, historySize = 1;
};
} // namespace cyfrin
