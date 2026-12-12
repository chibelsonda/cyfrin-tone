#pragma once

#include "features/neural-modeling/NamFile.h"

#include <juce_core/juce_core.h>

namespace cyfrin
{
struct NamLibraryEntry
{
    juce::File file;
    NamMetadata metadata;
    bool favorite;

    juce::String name() const;
};

class NamLibrary
{
public:
    struct Listing
    {
        std::vector<NamLibraryEntry> entries;
        unsigned unavailable = 0;
    };

    static Listing scan();
    static bool importCapture(const juce::File& source);
    static void setFavorite(const juce::File& capture, bool favorite);
    static bool jobCancelled();

private:
    static juce::File directory();
};
} // namespace cyfrin
