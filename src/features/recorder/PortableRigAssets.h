#pragma once

#include "core/graph/SignalRouting.h"

#include <juce_core/juce_core.h>

namespace cyfrin
{
/// Resolve a hash-named model or impulse response within the take's assets directory.
/// An invalid reference, symbolic link, or missing file yields an empty file.
juce::File resolvePackagedRigAsset(const juce::File& takeFolder, Slot slot, const juce::String& reference);

/// Verify the packaged file's bounded, content-addressed name independently of its modification timestamp.
bool matchesPackagedRigAsset(const juce::File& file);

/// Copy a validated model or impulse response to the take's assets directory on the file worker.
/// @param allowExternal Whether the user authorized including local model and impulse-response files.
/// @param packaged Whether the source came from a validated packaged reference.
/// @param destination Receives the copied file on success. The filename contains the content hash.
juce::Result packageRigAsset(const juce::File& source, const juce::File& takeFolder, Slot slot,
                             bool allowExternal, bool packaged, juce::File& destination);

/// Write a saved rig with project-relative references to any custom model and impulse-response files.
juce::Result packageRigSnapshot(const juce::File& source, const juce::File& destination, bool allowExternal);

/// Resolve any portable asset attributes in a decoded rig using its source filename as context.
juce::Result resolvePortableRigReferences(juce::XmlElement& xml, const juce::File& file);

/// Read a bounded preset payload, resolving and verifying portable references relative to its saved rig folder.
juce::Result readRigSnapshot(const juce::File& file, juce::MemoryBlock& destination);
} // namespace cyfrin
