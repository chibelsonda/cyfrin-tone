#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>

namespace cyfrin
{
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
    bool assign(int program, const juce::File& file);
    void clear(int program);
    std::unique_ptr<juce::XmlElement> saveAssignments() const;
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
