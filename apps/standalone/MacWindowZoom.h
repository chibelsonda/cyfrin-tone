#pragma once

namespace cyfrin
{
/// Read AppKit's work-area zoom state from the window that owns the JUCE peer's NSView.
bool isMacWindowZoomed(void* nativeView) noexcept;

/// Toggle AppKit zoom when needed. Call on the message thread while the view belongs to the window.
void setMacWindowZoomed(void* nativeView, bool enabled);
} // namespace cyfrin
