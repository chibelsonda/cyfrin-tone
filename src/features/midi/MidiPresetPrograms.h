#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>

namespace cyfrin
{
/// Local MIDI program mappings to saved rigs with callback-visible assignment flags.
class MidiPresetPrograms final
{
public:
    static constexpr int firstUserProgram = 24;
    static constexpr int programCount = 128;

    static constexpr bool isUserProgram(int program) noexcept
    {
        return program >= firstUserProgram && program < programCount;
    }

    bool isAssigned(int program) const noexcept;

    // Only isAssigned() is used on the audio thread. Paths and XML are owned by the message thread.
    juce::File file(int program) const;
    /// Set a saved rig reference for a valid user program.
    bool assign(int program, const juce::File& file);
    /// Remove the mapping for the given MIDI program.
    void clear(int program);
    /// Serialize standalone MIDI program assignments to settings XML.
    std::unique_ptr<juce::XmlElement> saveAssignments() const;
    /// Validate and reopen saved MIDI program assignments.
    bool restoreAssignments(const juce::XmlElement& xml);

private:
    struct Entry
    {
        juce::File file;
        std::atomic<bool> assigned { false };
    };

    static constexpr int userProgramCount = programCount - firstUserProgram;
    std::array<Entry, userProgramCount> entries;
};
} // namespace cyfrin
