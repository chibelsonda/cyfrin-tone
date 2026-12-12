#pragma once

#include "features/recorder/ReampLibrary.h"
#include "features/recorder/TakeExport.h"
#include "ui/components/PracticeView.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace cyfrin { class AudioFilePlayer; }

namespace cyfrin::ui
{
class RecorderView final : public juce::Component, private juce::Timer
{
public:
    RecorderView(Processor& processor, const juce::Value& colour);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    enum class OutputAction { exportStems, reamp };
    enum AuditionItem { dryItem = 1, processedItem, practiceMixItem, locateItem, firstReampItem };
    using OutputJob = std::function<TakeFileResult(const juce::File&)>;
    struct SessionReamp { juce::File takeFolder, file; };

    void timerCallback() override;
    void startTake();
    void selectFolder();
    void showExportMenu();
    void startReamp();
    void chooseOutputFolder(const juce::File& takeFolder, OutputAction action, OutputJob job);
    void finishOutput(OutputAction action, const juce::File& takeFolder, TakeFileResult result);
    void requestTakeScan();
    void updateSavedTakes(std::vector<Recorder::Take> takes);
    void setTake(std::optional<Recorder::Take> selected);
    void locateReamp();
    void noteReampVersion(const juce::File& takeFolder, const juce::File& file, bool sessionOnly);
    void requestReampScan();
    void scanReamps();
    void rebuildAuditionChoices(const juce::File& preferred);
    void updateAuditionSource();
    juce::File auditionFile() const;
    juce::File selectedAlternate() const;
    void showMessage(juce::String message);
    void drawWaveform(juce::Graphics& graphics, juce::Rectangle<int> area, const juce::String& caption,
                      juce::AudioThumbnail& thumbnail, double seconds, bool dry, bool showPlayhead);
    void drawLiveWaveform(juce::Graphics& graphics, juce::Rectangle<int> area, bool dry);

    Processor& processor;
    Recorder& recorder;
    AudioFilePlayer& player;
    PracticeSession& practice;
    PracticeView backing;
    juce::File destination;
    juce::TextButton record { "Record" }, pause { "Pause" }, stop { "Stop" }, play { "Play" };
    juce::TextButton folder { "Choose folder" }, reveal { "Show take files" }, refresh { "Refresh" };
    juce::TextButton exportButton { juce::String::fromUTF8("Export…") };
    juce::TextButton reampButton { juce::String::fromUTF8("Reamp…") };
    juce::ComboBox playbackSource, colourChoice, countIn, takeChoice;
    juce::Label colourLabel, countInLabel, takeLabel;
    juce::ToggleButton linkBacking { "Play backing with Record" };
    juce::ToggleButton savePracticeMix { "Save practice mix" };
    juce::Label status, elapsed, path;
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache cache { 4 };
    juce::AudioThumbnail dryWave { 256, formats, cache }, wetWave { 256, formats, cache }, alternateWave { 256, formats, cache };
    RecordingWaveform::Preview liveWaveform;
    juce::File previewTake;
    std::vector<Recorder::Take> savedTakes;
    std::vector<juce::File> reampVersions;
    std::vector<SessionReamp> sessionReamps;
    std::optional<Recorder::Take> take;
    juce::File latestSeen, pendingSelection, lastExport, lastReamp, pendingReampSelection;
    std::unique_ptr<juce::FileChooser> chooser, outputChooser;
    juce::Rectangle<int> panel, heading, dryLane, wetLane;
    std::optional<Recorder::State> displayedState;
    juce::String pendingOutputNotice;
    unsigned reampScanRevision = 0;
    int auditionItem = processedItem;
    bool displayedReady = false;
    bool scanning = false, scanRequested = false, scanningReamps = false, writingOutput = false;
    juce::ThreadPool fileJobs { 2 };
};
} // namespace cyfrin::ui
