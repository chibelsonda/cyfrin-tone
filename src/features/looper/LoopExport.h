#pragma once

#include "features/looper/PerformanceLooper.h"

#include <juce_core/juce_core.h>

namespace cyfrin
{
/// Write a stable loop snapshot to the chosen destination outside audio processing.
juce::Result exportLoop(const PerformanceLooper::Recording& loop, const juce::File& destination);
} // namespace cyfrin
