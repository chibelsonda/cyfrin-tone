#pragma once

#include "features/recorder/Recorder.h"

#include <span>
#include <vector>

namespace cyfrin
{
inline constexpr int reampTailSeconds = 4;

/// Whether a reamp variant is saved, linked only for the session, or incompatible.
enum class ReampLink { saved, sessionOnly, incompatible };

/// Check that a candidate reamp matches the original take's audio format and duration.
bool isReampForTake(const Recorder::Take& take, const juce::File& file);

// Validate the render and remember its path beside the original take.
ReampLink linkReampVersion(const Recorder::Take& take, const juce::File& file);

// Find complete reamps belonging to one take, oldest first. Call off the message thread.
std::vector<juce::File> scanReampVersions(const Recorder::Take& take, std::span<const juce::File> sessionFiles = {});
} // namespace cyfrin
