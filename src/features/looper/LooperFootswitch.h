#pragma once

#include "features/looper/PerformanceLooper.h"
#include "features/midi/MidiSwitches.h"

namespace cyfrin
{
inline constexpr std::array looperFootswitchLabels { "Record / Play / Overdub", "Stop", "Undo overdub", "Redo overdub" };

/// Apply standalone loop commands from MIDI and mix the current loop into the callback buffer.
bool renderStandaloneLoop(MidiSwitches& switches, PerformanceLooper& looper, juce::AudioBuffer<float>& buffer,
                          const juce::MidiBuffer& midi, bool& auditioning, double bpm) noexcept;
} // namespace cyfrin
