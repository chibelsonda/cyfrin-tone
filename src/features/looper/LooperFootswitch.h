#pragma once

#include "features/looper/PerformanceLooper.h"
#include "features/midi/MidiSwitches.h"

namespace cyfrin
{
inline constexpr std::array looperFootswitchLabels { "Record / Play / Overdub", "Stop", "Undo overdub", "Redo overdub" };

/// Dispatch standalone MIDI in timestamp order and mix the current loop when @p renderLoop is true.
/// The arrangement can suppress Looper audio and commands while still receiving Recorder actions.
bool renderStandaloneLoop(MidiSwitches& switches, PerformanceLooper& looper, juce::AudioBuffer<float>& buffer,
                          const juce::MidiBuffer& midi, bool& auditioning, double bpm, bool renderLoop = true) noexcept;
} // namespace cyfrin
