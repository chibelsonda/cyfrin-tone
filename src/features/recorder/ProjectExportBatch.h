#pragma once

#include "features/recorder/RecordingProject.h"

namespace cyfrin
{
/// One immutable export request. File outputs include their extension. Stem sets use an unused directory.
struct ProjectDelivery
{
    /// Tracks and groups deliver a summable set with a single wet return. DI is a separate mono set.
    enum class Source { master, backing, hall, tracks, groups, dry };
    Source source = Source::master;
    juce::File output;
    ProjectLoop range;
    int bits = 24, tailMilliseconds = 0;

    bool stems() const noexcept { return source >= Source::tracks; }
};

/// Check all destination names, ranges and formats before starting the first render. Never call from audio.
juce::Result validateDeliveries(const RecordingProject& project, std::span<const ProjectDelivery> rows);

/// Render serially from a single worker snapshot. Each completed row is published independently.
/// Cancellation or a failure leaves earlier complete files intact and stops remaining work.
juce::Result exportProjectBatch(const RecordingProject& project, std::span<const ProjectDelivery> rows,
                                const ExportControl& control = {});
} // namespace cyfrin
