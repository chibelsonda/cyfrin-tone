#pragma once

#include "features/presets/PresetFiles.h"

#include <functional>
#include <vector>

namespace cyfrin
{
struct SetlistEntry
{
    PresetReference preset;
    juce::String song, section;

    bool operator==(const SetlistEntry&) const = default;
};

struct Setlist
{
    juce::String id, name;
    std::vector<SetlistEntry> entries;

    bool operator==(const Setlist&) const = default;
};

class SetlistLibrary final
{
public:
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

    juce::Result read(State& state) const;
    juce::Result create(const juce::String& name) const;
    juce::Result update(const Setlist& previous, Setlist updated) const;
    juce::Result remove(const Setlist& previous) const;
    juce::Result select(const juce::String& id) const;

private:
    juce::Result edit(const std::function<juce::Result(State&)>& apply) const;
    juce::File indexFile;
};
} // namespace cyfrin
