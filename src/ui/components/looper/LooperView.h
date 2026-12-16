#pragma once

#include "features/looper/PerformanceLooper.h"
#include "ui/controls/IconButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin { class Processor; class AudioFilePlayer; class MidiSwitches; }

namespace cyfrin::ui
{
/// Message-thread view of the standalone looper's transport and export commands.
class LooperView final : public juce::Component, private juce::Timer
{
public:
    /// Bind the standalone loop transport, level, MIDI settings, and export action.
    explicit LooperView(Processor& processor);
    ~LooperView() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void visibilityChanged() override;

private:
    /// Update transport availability and repaint progress from the latest audio-thread snapshot.
    void timerCallback() override;
    void send(PerformanceLooper::Command command);
    /// Offer loop timing, clear, and footswitch assignments from the same settings menu.
    void showSettings();
    /// Build the MIDI settings submenu using the current assignment and Learn state.
    juce::PopupMenu footswitchMenu();
    /// Start the save dialog for an exported loop.
    void chooseExportFile();
    /// Report a worker's loop export result on the message thread.
    void finishExport(const juce::File& file, const juce::Result& result);

    PerformanceLooper& looper;
    MidiSwitches& midiSwitches;
    AudioFilePlayer& audition;
    PerformanceLooper::Status status;
    IconButton record { "Record", IconButton::Icon::record, true }, play { "Play", IconButton::Icon::play };
    juce::TextButton overdub { "Overdub" };
    IconButton stop { "Stop", IconButton::Icon::stop }, undo { "Undo", IconButton::Icon::undo }, redo { "Redo", IconButton::Icon::redo };
    juce::TextButton exportButton { "Export WAV" };
    IconButton settings { "Looper settings", IconButton::Icon::settings };
    juce::Label levelLabel, exportNotice;
    juce::Slider level;
    juce::Rectangle<int> heading, feedback, clock, timeline;
    std::unique_ptr<juce::FileChooser> exportChooser;
    juce::File lastExport;
    juce::ThreadPool exportJobs { 1 };
    bool exporting = false;
};
} // namespace cyfrin::ui
