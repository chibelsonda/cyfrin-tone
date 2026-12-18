#pragma once

#include "core/graph/SignalRouting.h"

namespace cyfrin
{
/// Editable starting points using the installed slot registry and circuit models.
enum class RoutingTemplate { classic, dual, triple, quad, wetDryWet, cabinets, distortion, compression, ambient, bass };
inline constexpr std::array routingTemplateNames {
    "Classic serial rig", "Dual amplifier blend", "Triple amplifier rig", "Four amplifier rig",
    "Wet-Dry-Wet lead", "Dual cabinet blend", "Parallel distortion", "Parallel compression",
    "Ambient lead", "Frequency split bass"
};

/// Factory routing and bank controls for the editor, renderer and verification tools.
struct RoutingRig
{
    RackChain chain;
    Values first = defaults(), second = defaults();
};

/// Create a complete default rig on the control thread. No external asset is required.
RoutingRig routingTemplate(RoutingTemplate choice);
} // namespace cyfrin
