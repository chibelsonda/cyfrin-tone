#pragma once

#include "features/presets/PresetFiles.h"

#include <functional>
#include <vector>

namespace cyfrin
{
/// Preset reference and cue data for a single position in a live setlist.
struct SetlistEntry
{
    PresetReference preset;
    juce::String song, section;

    bool operator==(const SetlistEntry&) const = default;
};

/// Named collection of live setlist entries in performance order.
struct Setlist
{
    juce::String id, name;
    std::vector<SetlistEntry> entries;

    bool operator==(const Setlist&) const = default;
};

/// Filesystem-backed live setlist collection with guarded updates.
class SetlistLibrary final
{
public:
    /// Persisted setlists and active selection identity.
    struct State
    {
        std::vector<Setlist> lists;
        juce::String activeId;

        const Setlist* active() const;
    };

    static constexpr int maximumLists = 32;
    static constexpr int maximumEntries = 128;

    SetlistLibrary();
    explicit SetlistLibrary(juce::File file);

    /// Load the contents and active selection from the on-disk index.
    juce::Result read(State& state) const;
    /// Persist a new setlist with the chosen display name.
    juce::Result create(const juce::String& name) const;
    /// Apply an edited setlist when the previous snapshot still matches the saved entry.
    juce::Result update(const Setlist& previous, Setlist updated) const;
    /// Delete the saved setlist only when it still matches the supplied snapshot.
    juce::Result remove(const Setlist& previous) const;
    /// Persist the selected setlist identity.
    juce::Result select(const juce::String& id) const;

private:
    /// Load the latest state, apply a validated edit, and publish the updated index.
    juce::Result edit(const std::function<juce::Result(State&)>& apply) const;
    juce::File indexFile;
};
} // namespace cyfrin
