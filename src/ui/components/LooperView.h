#pragma once

#include "features/looper/PerformanceLooper.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin { class Processor; class AudioFilePlayer; class MidiSwitches; }

namespace cyfrin::ui
{
/// Message-thread view of the standalone looper's transport and export commands.
class LooperView final : public juce::Component, private juce::Timer
{
public:
    explicit LooperView(Processor& processor);
    ~LooperView() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void send(PerformanceLooper::Command command);
    void showFootswitchMenu();
    /// Start the save dialog for an exported loop.
    void chooseExportFile();
    /// Report a worker's loop export result on the message thread.
    void finishExport(const juce::File& file, const juce::Result& result);

    PerformanceLooper& looper;
    MidiSwitches& midiSwitches;
    AudioFilePlayer& audition;
    PerformanceLooper::Status status;
    juce::TextButton record { "Record" }, play { "Play" }, overdub { "Overdub" };
    juce::TextButton stop { "Stop" }, undo { "Undo" }, redo { "Redo" }, clear { "Clear" };
    juce::TextButton quantize { "Bar quantize" }, tempoSync { "Tempo sync" };
    juce::TextButton exportButton { "Export WAV" };
    juce::TextButton midiButton { "MIDI footswitch" };
    juce::Label levelLabel, exportNotice;
    juce::Slider level;
    juce::Rectangle<int> panel, heading, timeline;
    std::unique_ptr<juce::FileChooser> exportChooser;
    juce::File lastExport;
    juce::ThreadPool exportJobs { 1 };
    bool exporting = false;
};
} // namespace cyfrin::ui
