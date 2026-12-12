#include "features/midi/MidiPresetPrograms.h"

namespace cyfrin
{
namespace
{
constexpr auto rootTag = "MidiPresetPrograms";
constexpr auto assignmentTag = "Assignment";

bool validPresetPath(const juce::String& path)
{
    return path.length() <= 4096 && juce::File::isAbsolutePath(path) && path.endsWithIgnoreCase(".cyfrin");
}
} // namespace

bool MidiPresetPrograms::isAssigned(int program) const noexcept
{
    return isUserProgram(program) && entries[program - firstUserProgram].assigned.load(std::memory_order_relaxed);
}

juce::File MidiPresetPrograms::file(int program) const
{
    return isUserProgram(program) ? entries[program - firstUserProgram].file : juce::File {};
}

bool MidiPresetPrograms::assign(int program, const juce::File& file)
{
    if (!isUserProgram(program) || !validPresetPath(file.getFullPathName()))
        return false;
    auto& entry = entries[program - firstUserProgram];
    entry.file = file;
    entry.assigned.store(true, std::memory_order_relaxed);
    return true;
}

void MidiPresetPrograms::clear(int program)
{
    if (!isUserProgram(program))
        return;
    auto& entry = entries[program - firstUserProgram];
    entry.assigned.store(false, std::memory_order_relaxed);
    entry.file = juce::File {};
}

std::unique_ptr<juce::XmlElement> MidiPresetPrograms::saveAssignments() const
{
    auto xml = std::make_unique<juce::XmlElement>(rootTag);
    for (int program = firstUserProgram; program < programCount; ++program)
        if (const auto path = file(program); path != juce::File {})
        {
            auto* child = xml->createNewChildElement(assignmentTag);
            child->setAttribute("program", program);
            child->setAttribute("file", path.getFullPathName());
        }
    return xml;
}

bool MidiPresetPrograms::restoreAssignments(const juce::XmlElement& xml)
{
    if (!xml.hasTagName(rootTag) || xml.getNumChildElements() > userProgramCount)
        return false;
    std::array<juce::File, userProgramCount> saved;
    for (const auto* child : xml.getChildIterator())
    {
        const auto number = child->getStringAttribute("program");
        const auto program = number.getIntValue();
        const auto path = child->getStringAttribute("file");
        if (!child->hasTagName(assignmentTag) || child->getNumChildElements() != 0
            || number.isEmpty() || number.length() > 3 || !number.containsOnly("0123456789")
            || !isUserProgram(program) || !validPresetPath(path) || saved[program - firstUserProgram] != juce::File {})
            return false;
        saved[program - firstUserProgram] = juce::File(path);
    }
    for (int i = 0; i < userProgramCount; ++i)
    {
        entries[i].file = std::move(saved[i]);
        entries[i].assigned.store(entries[i].file != juce::File {}, std::memory_order_relaxed);
    }
    return true;
}
} // namespace cyfrin
