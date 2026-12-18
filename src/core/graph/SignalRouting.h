#pragma once

#include "core/graph/PathGraph.h"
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

/**
 * @brief Stores the stable slot permutation, visible membership, and either quick A/B or a validated path graph.
 *
 * Bypassing a member changes its enable parameter. Removing it changes
 * membership while preserving its slot identity and saved settings.
 */
struct RackChain
{
    RackOrder order = defaultRackOrder;
    SlotMask included = studioEffects;
    ParallelSection parallel;
    PathGraph graph;

    /// Expand serial or legacy two-branch routing for editing on the control thread.
    PathGraph editableGraph() const noexcept;
    /// Reconcile the visible slot permutation and membership with an edited cable sequence.
    bool setGraph(const PathGraph& edited) noexcept;

    RackChain() = default;
    RackChain(const RackOrder& routing, SlotMask members, ParallelSection section = {}) noexcept
        : order(routing), included(members), parallel(section) {}
    RackChain(const Order& legacy, SlotMask members) noexcept : RackChain(rackOrder(legacy), members) {}

    bool contains(Slot slot) const noexcept { return included.test(index(slot)); }
    bool contains(Effect effect) const noexcept { return contains(primarySlot(effect)); }
    /// Include the amp and cabinet assets of an additional pair only while its path exists.
    bool usesAsset(Slot slot) const noexcept
    {
        const auto bank = assetBank(slot);
        if (bank < bankCount)
            return contains(slot);
        for (unsigned i = 0; i < graph.size; ++i)
            if (graph.nodes[i].kind == PathGraph::Kind::path && graph.strips[graph.nodes[i].id].rig == bank - bankCount + 1)
                return true;
        return false;
    }
    /// Return the position among installed slots, excluding hidden entries in the stable permutation.
    std::size_t visiblePosition(Slot slot) const noexcept;
    /// Translate the visible split into the section boundaries used by the renderer.
    ParallelSection renderSection() const noexcept;
    /// Check slot order, membership, and split boundaries before publishing the route.
    bool valid() const noexcept;
    /// Mask processing for removed slots while retaining parameter values for installed effects.
    Values renderValues(Values values, bool duplicates = false) const noexcept;
    bool operator==(const RackChain&) const = default;
};

/// Set whether a preset recall may carry removed tails or must end any existing spillover.
enum class TailRecall { none, clear, carry };

/// Immutable route with reset revisions that survive skipped edits in the audio reader.
struct RackPlayback
{
    RackChain chain;
    // Tracks removals and explicit tail resets even if the audio thread skips a published route.
    std::array<unsigned, slotCount> removalRevisions {};
    unsigned tailRecallRevision = 0;
    SlotMask spilloverRemovals {};
    /// Retained EQ slots whose switches and settings match at this preset recall.
    SlotMask spilloverEq {};
};

/// Translate the preset's saved membership and route into the current rack representation.
RackChain presetRack(const Preset& preset) noexcept;

/**
 * @brief Validates rack edits and maintains the bounded undo history.
 *
 * Control-side edits and state() serialize through the history mutex.
 * audioPlayback() is the single audio reader of the published snapshot and
 * may skip edits. The removal revisions let DSP still discard removed tails.
 */
class SignalRouting final
{
public:
    /// Select the side of an insertion anchor.
    enum class Placement { before, after };

    /// Control-side route snapshot with the current undo and redo availability.
    struct State
    {
        RackChain chain;
        bool canUndo;
        bool canRedo;
    };

    /// Read the latest immutable playback state on the single audio consumer.
    RackPlayback audioPlayback() noexcept { return livePlayback.read(); }
    RackChain audioChain() noexcept { return audioPlayback().chain; }
    /// Copy the editable route and history availability under the control-side mutex.
    State state() const;
    /// Replace route and history, optionally resetting tails or sharing matching EQ for a preset recall.
    void restore(const RackChain& chain, SlotMask resetTails = {}, TailRecall recall = TailRecall::none,
                 SlotMask spilloverEq = {});
    /// Commit a complete validated edit as one undo step. Reject stale menu actions.
    bool editGraph(const RackChain& expected, const PathGraph& edited);
    /// Reorder an installed slot at a target position. Return whether a valid route was committed.
    bool move(Slot source, Slot target);
    /// Install an available slot before or after an anchor. The sentinel anchor selects default placement.
    bool insert(Slot slot, Slot anchor = Slot::count, Placement placement = Placement::after);
    /// Remove membership and publish a removal revision for the audio reader.
    bool remove(Slot slot);
    /// Install a replacement in the original slot's routing position.
    bool replace(Slot source, Slot target);
    /// Start the parallel region at the specified member, when the resulting route is valid.
    bool splitBefore(Slot slot);
    /// Collapse the parallel layout into the current serial order.
    bool makeSerial();
    /// Move an installed slot into the chosen routing lane.
    bool moveToSection(Slot slot, ChainSection section);
    /// Publish the preceding edit when available.
    bool undo();
    /// Publish the following undone edit when available.
    bool redo();

    /// Serialize a supported prefix of the slot permutation as two hex digits per slot.
    static std::string encodeRack(const RackOrder& order, std::size_t encodedSlots = slotCount);
    /// Decode and validate the encoded slot permutation, supplying defaults for slots introduced later.
    static std::optional<RackOrder> decodeRack(std::string_view text, std::size_t encodedSlots = slotCount) noexcept;
    /// Restore a route from the historical hexadecimal representation.
    static std::optional<RackOrder> decodeLegacyRack(std::string_view text, std::size_t encodedSlots) noexcept;
    /// Serialize the membership mask as unsigned decimal words.
    static std::string encodeMembership(SlotMask mask);
    /// Parse legacy or multiword membership and validate it against the supported slots.
    static std::optional<SlotMask> decodeMembership(std::string_view text, SlotMask supportedSlots) noexcept;
    /// Decode the earlier packed effect-order representation.
    static Order decodeLegacyOrder(unsigned bits) noexcept;
    /// Decode a historical packed rack order and restore the slots absent from that version.
    static RackOrder decodeLegacyRack(std::uint64_t bits, std::size_t encodedSlots) noexcept;

private:
    /// Record a valid control-side route as a new undo entry and publish it. The edit mutex is held by the caller.
    void commit(const RackChain& chain);
    /// Publish persistent reset counters and the removed tail and retained EQ candidates of this edit.
    void publish(const RackChain& chain, SlotMask resetTails = {}, TailRecall recall = TailRecall::none,
                 SlotMask spilloverEq = {}) noexcept;
    static constexpr std::size_t historyCapacity = 33;
    RealtimeSnapshot<RackPlayback> livePlayback;
    RackPlayback publishedPlayback;
    mutable std::mutex mutex;
    std::array<RackChain, historyCapacity> history {};
    std::size_t cursor = 0, historySize = 1;
};
} // namespace cyfrin
