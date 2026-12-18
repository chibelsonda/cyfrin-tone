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
    /// Return the logical height of the embedded transport, optional status, and waveform.
    int embeddedHeight() const noexcept;
    /// Restore the Recorder preference for starting the backing track with a take.
    void setPlayWithRecord(bool enabled);
    bool playsWithRecord() const noexcept { return playWithRecord.getToggleState(); }
    /// Apply the Recorder's current capture and project-edit availability to embedded commands.
    void setRecorderControlsEnabled(bool canLink, bool canAddToArrangement);
    std::function<void()> onEmbeddedHeightChanged, onPlayWithRecordChanged, onAddToArrangement;
    /// Toggle the valid A/B loop through the shared Practice transport.
    void toggleBackingLoop();

private:
    /// Use the standard slider for keyboard and accessibility seeking while Recorder paints its waveform underneath.
    class Playhead final : public juce::Slider
    {
    public:
        explicit Playhead(PracticeView& view) : owner(view) {}
        void paint(juce::Graphics& graphics) override;
        /// Reserve Shift-drag for the owner's A/B selection gesture in the embedded player.
        void mouseDown(const juce::MouseEvent& event) override;
        void mouseDrag(const juce::MouseEvent& event) override;
        void mouseUp(const juce::MouseEvent& event) override;

    private:
        PracticeView& owner;
        bool definingLoop = false;
    };

    /// Refresh transport controls and load a waveform when the embedded player is visible.
    /// Schedule pending A/B speed increases through the existing practice file worker.
    void timerCallback() override;
    void refreshTuner();
    /// Offer practice-session file commands without adding controls to the embedded Recorder player.
    void showSessionMenu();
    /// Offer playback settings and the embedded player's loop, file, and project commands.
    void showPlaybackMenu();
    /// Fit the Practice toolbars and level strip while leaving the center to the backing waveform.
    void layoutWorkspace();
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
    int restSeconds = 0, stepEvery = 0; // Temporary practice controls, cleared with the loop.
    std::unique_ptr<MetronomeControls> metronome;
    std::unique_ptr<TunerView> tuner;
    IconButton tunerButton { "Tuner", IconButton::Icon::tuner };
    juce::TextButton open { "Import track" };
    IconButton play { "Play" }, stop { "Stop" };
    juce::TextButton sessionMenu { "Session" }, playbackMenu { "Playback" };
    juce::TextButton locateBacking { "Locate backing track" };
    juce::TextButton setA { "Set A" }, setB { "Set B" }, loop { "Loop" }, clearLoop { "Clear" };
    Playhead position;
    juce::Slider backingLevel, guitarLevel;
    IconButton waveformToggle { "Show or hide backing waveform", IconButton::Icon::chevronDown };
    juce::ToggleButton playWithRecord { "Play with Record" };
    juce::Label trackName, time, message, loopTimes, backingLabel, guitarLabel;
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache cache { 2 };
    juce::AudioThumbnail waveform { 512, formats, cache };
    juce::File displayedFile;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> heading, waveArea;
    unsigned displayedRevision = 0;
    int workspaceHeaderBottom = 0;
    bool seeking = false, chooserOpen = false, waveformExpanded = true, canAddBacking = false;
    std::optional<double> selectionStart, selectionEnd;
};
} // namespace cyfrin::ui
