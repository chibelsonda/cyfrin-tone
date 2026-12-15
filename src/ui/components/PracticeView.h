#pragma once

#include "ui/controls/IconButton.h"
#include "ui/controls/MetronomeControls.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <optional>

namespace cyfrin { class PracticeSession; class Recorder; }

namespace cyfrin::ui
{
class TunerView;

/// Shares the same backing transport in the standalone workspace and the embedded Recorder panel.
class PracticeView final : public juce::Component, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    enum class Layout { workspace, embedded };
    PracticeView(Processor& processor, const juce::Value& colour, Layout layout);
    ~PracticeView() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    /// Check whether a dropped file can be opened as a practice track.
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    /// Start loading the candidate practice file outside the audio callback.
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    /// Open a chooser for a new backing track.
    void chooseTrack(bool relink = false);
    void setDetailsVisible(bool visible);
    /// Toggle the valid A/B loop through the shared Practice transport.
    void toggleBackingLoop();

private:
    /// Refresh transport controls and load a waveform when the embedded player is visible.
    void timerCallback() override;
    void refreshTuner();
    /// Choose a saved practice session and apply its persisted controls.
    void chooseSession(bool forSave);
    bool transportLocked() const noexcept;
    bool transportReady() const noexcept;
    juce::Rectangle<int> waveformBounds() const noexcept;
    /// Convert the horizontal waveform coordinate to playback seconds.
    double timeAt(int x) const noexcept;

    Processor& processor;
    PracticeSession& practice;
    const Recorder& recorder;
    juce::Value colourSelection;
    const Layout layout;
    std::unique_ptr<MetronomeControls> metronome;
    std::unique_ptr<TunerView> tuner;
    juce::TextButton tunerButton { "Tuner" };
    juce::TextButton open { "Import track" };
    IconButton play { "Play" }, stop { "Stop" };
    juce::TextButton openSession { "Open session" }, saveSession { "Save session" };
    juce::TextButton locateBacking { "Locate backing track" };
    juce::TextButton setA { "Set A" }, setB { "Set B" }, loop { "Loop" }, clearLoop { "Clear" };
    juce::TextButton keepPitch { "Keep pitch" };
    juce::ComboBox speed, transpose;
    juce::Slider position, backingLevel, guitarLevel;
    juce::Label trackName, time, message, loopTimes, speedLabel, transposeLabel, backingLabel, guitarLabel;
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache cache { 2 };
    juce::AudioThumbnail waveform { 512, formats, cache };
    juce::File displayedFile;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> panel, heading, waveArea;
    unsigned displayedRevision = 0;
    bool seeking = false, chooserOpen = false, detailsVisible = true;
    std::optional<double> selectionStart, selectionEnd;
};
} // namespace cyfrin::ui
