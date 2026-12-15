#pragma once

#include "core/graph/Rack.h"
#include "features/effects/utility/AbyRouter.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <memory>
#include <optional>

namespace cyfrin
{
/**
 * @brief Translates incoming standalone MIDI into mapped actions.
 *
 * MIDI Learn, persistence, and application of host-visible parameter changes
 * belong to the control side. The audio callback can consume looper commands
 * and queue switch or expression changes for the message thread.
 */
class MidiSwitches final
{
public:
    /// Stable expression destination and its portable parameter assignment.
    struct ExpressionControl { Slot slot; Param parameter; const char* id; };
    static constexpr std::array expressionControls {
        ExpressionControl { Slot::wah, Param::wahPosition, "wah-position" },
        ExpressionControl { Slot::wah2, Param::wahPosition, "wah-position-2" },
        ExpressionControl { Slot::volumePedal, Param::volumePosition, "volume-position" },
        ExpressionControl { Slot::volumePedal2, Param::volumePosition, "volume-position-2" },
        ExpressionControl { Slot::expressionPitch, Param::expressionPitchPosition, "pitch-position" },
        ExpressionControl { Slot::expressionPitch2, Param::expressionPitchPosition, "pitch-position-2" }
    };
    /// Actions and continuous controls available to the MIDI mapping system.
    enum class Target : unsigned
    {
        loopAdvance, loopStop, loopUndo, loopRedo, rigBypass, firstRackSwitch,
        firstAby = firstRackSwitch + slotCount,
        firstExpression = firstAby + abyModes.size(),
        livePrevious = firstExpression + expressionControls.size(), liveNext, none
    };
    /// Type of MIDI message used for a binding.
    enum class Kind { none, controller, note };
    /// MIDI channel and note or controller number used to match an incoming message.
    struct Binding
    {
        Kind kind = Kind::none;
        int number = 0;
        int channel = 0; // Zero matches any MIDI channel.
    };
    static constexpr auto targetCount = static_cast<unsigned>(Target::none);
    static constexpr auto switchCount = static_cast<unsigned>(Target::firstExpression);
    using Toggles = std::array<bool, static_cast<unsigned>(Target::firstAby)>;
    using ExpressionPositions = std::array<int, expressionControls.size()>;

    static constexpr Target rackTarget(Slot slot) noexcept
    {
        return index(slot) < slotCount
            ? static_cast<Target>(static_cast<unsigned>(Target::firstRackSwitch) + index(slot)) : Target::none;
    }

    static constexpr Target expressionTarget(Slot slot) noexcept
    {
        for (std::size_t i = 0; i < expressionControls.size(); ++i)
            if (expressionControls[i].slot == slot)
                return static_cast<Target>(switchCount + i);
        return Target::none;
    }

    static constexpr bool isExpression(Target target) noexcept
    {
        return target >= Target::firstExpression && target < Target::livePrevious;
    }

    static constexpr Target abyTarget(AbyMode mode) noexcept
    {
        return static_cast<Target>(static_cast<unsigned>(Target::firstAby) + static_cast<unsigned>(mode));
    }

    MidiSwitches();
    Binding binding(Target target) const noexcept;
    Target learning() const noexcept;
    /// Arm the selected control to capture the next compatible MIDI input.
    void learn(Target target) noexcept;
    /// Cancel a pending learn request for looper controls.
    void cancelLooperLearn() noexcept;
    /// Clear the selected mapping.
    void clear(Target target) noexcept;
    /// Reset transient looper mapping and input state.
    void resetLooper() noexcept;
    bool looperEnabled() const noexcept { return loopEnabled.load(std::memory_order_relaxed); }
    void setLooperEnabled(bool value) noexcept { loopEnabled.store(value, std::memory_order_relaxed); }

    // The message thread owns Live activation and consumes its queued navigation.
    void setLiveNavigationEnabled(bool enabled) noexcept;
    /// Consume a pending live preset navigation direction on the message thread.
    std::optional<int> takeLivePresetStep() noexcept;

    // The audio callback handles learning, publishes expression and navigation, and returns matched rack switches.
    Target match(juce::MidiMessageMetadata event) noexcept;
    /// Queue a discrete toggle to be consumed by the message-thread controller.
    void queueToggle(Target target) noexcept;
    /// Consume pending discrete switch actions accumulated by the MIDI callback.
    Toggles takeToggles() noexcept;
    /// Consume the latest queued parallel branch selection.
    std::optional<AbyMode> takeAbySelection() noexcept;
    /// Consume pending expression values for mapped targets.
    ExpressionPositions takeExpressionPositions() noexcept;

    /// Snapshot the current standalone MIDI bindings into settings XML.
    std::unique_ptr<juce::XmlElement> saveAssignments() const;
    /// Restore validated standalone MIDI assignments from XML.
    bool restoreAssignments(const juce::XmlElement& xml);
    /// Migrate earlier looper-only MIDI mappings.
    bool restoreLegacyLooperAssignments(const juce::String& saved);

private:
    using Encoded = std::uint16_t;
    using Map = std::array<Encoded, targetCount>;
    static unsigned number(Target target) noexcept { return static_cast<unsigned>(target); }
    static bool isLooper(Target target) noexcept { return number(target) < number(Target::rigBypass); }
    /// Decode the compact persisted binding representation.
    static Binding decode(Encoded data) noexcept;
    /// Pack one binding for atomic publication and persistence.
    static Encoded encode(Binding binding) noexcept;
    /// Validate the encoded assignment map before restoring it.
    static bool valid(Map entries) noexcept;
    /// Publish the selected binding to the target mapping.
    void assign(Target target, Binding binding) noexcept;
    /// Clear the armed learning state after processing a valid input.
    void finishLearn() noexcept;
    void cancelUncapturedLearn(Target first, Target end) noexcept;
    /// Translate a matching MIDI press to a deferred live preset navigation request.
    void queueLivePresetStep(Binding input) noexcept;

    struct LivePresetPress
    {
        unsigned session;
        Target target;
        Encoded binding;
    };

    static_assert(std::atomic<Encoded>::is_always_lock_free);
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    static_assert(std::atomic<bool>::is_always_lock_free);
    std::array<std::atomic<Encoded>, targetCount> assignments {};
    std::array<std::atomic<unsigned>, std::tuple_size_v<Toggles>> pending {};
    std::array<std::atomic<unsigned>, expressionControls.size()> pendingExpression {};
    std::atomic<unsigned> pendingAby { 0 };
    std::array<LivePresetPress, 32> livePresses {};
    juce::AbstractFifo liveQueue { static_cast<int>(livePresses.size()) };
    // The low bit enables navigation. The remaining bits distinguish separate Live visits.
    std::atomic<unsigned> liveSession { 0 };
    // Upper bits identify the armed target. Lower bits carry the first captured press.
    std::atomic<unsigned> learnRequest { 0 };
    std::atomic<bool> loopEnabled { false }, hasToggles { false };
};
} // namespace cyfrin
