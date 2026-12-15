#pragma once

#include "core/graph/Rack.h"

#include <juce_core/juce_core.h>

#include <array>
#include <optional>

namespace cyfrin
{
/// Per-slot switch state and installed membership saved for one live scene.
struct LiveScene
{
    SlotMask captured, enabled;
};

/// Versioned scene collection embedded in the rig state.
struct LiveScenes
{
    static constexpr std::size_t capacity = 4;

    std::array<std::optional<LiveScene>, capacity> slots;
    std::optional<std::size_t> selected;

    /// Append scene data to the rig's XML state.
    void write(juce::XmlElement& rig) const;
    /// Read available scene data from rig XML with defaults for absent entries.
    static LiveScenes read(const juce::XmlElement& rig);
};

/// Apply saved switch states for the installed slots to their primary and duplicate parameter banks.
void applySceneSwitches(const LiveScene& scene, SlotMask installed, Values& primary, Values& duplicate) noexcept;
} // namespace cyfrin
