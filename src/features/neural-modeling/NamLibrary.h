#pragma once

#include "features/neural-modeling/NamFile.h"

#include <juce_core/juce_core.h>

namespace cyfrin
{
/// One local neural capture and its loaded metadata.
struct NamLibraryEntry
{
    juce::File file;
    NamMetadata metadata;
    bool favorite;

    juce::String name() const;
};

/// Filesystem catalog for validated user capture copies and their local metadata. Use from the control side.
class NamLibrary
{
public:
    /// Readable library entries and the count that could not be opened or validated.
    struct Listing
    {
        std::vector<NamLibraryEntry> entries;
        unsigned unavailable = 0;
    };

    /// Enumerate validated local model metadata on a worker.
    static Listing scan();
    /// Validate the source model and create a local library copy. Return whether it was admitted.
    static bool importCapture(const juce::File& source);
    /// Update the favorite marker for the given local capture.
    static void setFavorite(const juce::File& capture, bool favorite);
    /// Check for cancellation of the current library worker job.
    static bool jobCancelled();

private:
    static juce::File directory();
};
} // namespace cyfrin
