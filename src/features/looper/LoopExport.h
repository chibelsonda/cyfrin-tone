#pragma once

#include "features/looper/PerformanceLooper.h"

#include <juce_core/juce_core.h>

namespace cyfrin
{
juce::Result exportLoop(const PerformanceLooper::Recording& loop, const juce::File& destination);
} // namespace cyfrin
