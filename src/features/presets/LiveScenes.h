#pragma once

#include "core/graph/Rack.h"

#include <juce_core/juce_core.h>

#include <array>
#include <optional>

namespace cyfrin
{
struct LiveScene
{
    SlotMask captured, enabled;
};

struct LiveScenes
{
    static constexpr std::size_t capacity = 4;

    std::array<std::optional<LiveScene>, capacity> slots;
    std::optional<std::size_t> selected;

    void write(juce::XmlElement& rig) const;
    static LiveScenes read(const juce::XmlElement& rig);
};

void applySceneSwitches(const LiveScene& scene, SlotMask installed, Values& primary, Values& duplicate) noexcept;
} // namespace cyfrin
