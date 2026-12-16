#pragma once

#include <juce_core/juce_core.h>

namespace cyfrin
{
struct NamCaptureCheck;

namespace ui
{
/// Format the same WAV diagnostics for imported files and direct hardware captures.
juce::String describeNamCaptureCheck(const NamCaptureCheck& check);
}
} // namespace cyfrin
