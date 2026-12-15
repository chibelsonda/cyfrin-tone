#include "features/looper/LooperFootswitch.h"

#include <algorithm>

namespace cyfrin
{
bool renderStandaloneLoop(MidiSwitches& switches, PerformanceLooper& looper, juce::AudioBuffer<float>& buffer,
                          const juce::MidiBuffer& midi, bool& auditioning, double bpm, bool renderLoop) noexcept
{
    using Command = PerformanceLooper::Command;
    constexpr std::array commands { Command::advance, Command::stop, Command::undo, Command::redo };
    static_assert(commands.size() == static_cast<unsigned>(MidiSwitches::Target::rigBypass));
    const auto length = buffer.getNumSamples();
    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int start = 0;
    auto pending = Command::none;
    bool mixed = false;
    const auto renderUntil = [&](int end)
    {
        if (renderLoop && end > start)
        {
            if (pending == Command::advance)
                auditioning = false;
            mixed = looper.process(left + start, right != nullptr ? right + start : nullptr,
                                   end - start, !auditioning, bpm, pending) || mixed;
            start = end;
        }
    };

    for (const auto event : midi)
    {
        if (event.samplePosition >= length)
            continue;

        const auto target = switches.match(event);
        if (target == MidiSwitches::Target::none)
            continue;
        const auto index = static_cast<unsigned>(target);
        if (index < commands.size())
        {
            renderUntil(std::max(0, event.samplePosition));
            // Simultaneous Looper messages share a sample. Let the last command win.
            pending = commands[index];
        }
        else
            switches.queueToggle(target);
    }
    renderUntil(length);
    return mixed;
}
} // namespace cyfrin
