#pragma once

#include "features/recorder/CameraPreview.h"
#include "features/recorder/ReampLibrary.h"
#include "features/recorder/TakeExport.h"
#include "ui/components/PracticeView.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>

namespace cyfrin { class AudioFilePlayer; }

namespace cyfrin::ui
{
class RecorderView final : public juce::Component, private juce::Timer
{
public:
    RecorderView(Processor& processor, const juce::Value& colour);
    ~RecorderView() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseDown(const juce::MouseEvent& event) override;

private:
    enum class OutputAction { exportStems, reamp };
    enum AuditionItem { dryItem = 1, processedItem, practiceMixItem, backingItem, microphoneItem, cameraMicItem,
                        inputGainItem, locateItem, firstReampItem };
    using OutputJob = std::function<TakeFileResult(const juce::File&, const ExportControl&)>;
    struct SessionReamp { juce::File takeFolder, file; };
    struct AudioExportState
    {
        std::atomic<float> progress { 0.0f };
        std::atomic<bool> cancelRequested { false };
    };

    void timerCallback() override;
    void startTake();
    void showCaptureSettings();
    void saveCapturePreferences();
    void chooseRecoveryFolder();
    void showMixer();
    void showTimelineMenu();
    void showTakeEditDialog();
    void showTrackGainDialog();
    TakeTrack auditionTrack() const noexcept;
    void applyTakeEdit(const TakeEdit& edit, int historyStep = 0);
    void loadSelectedEdit();
    void requestTimelineThumbnails();
    void startVideoReview();
    void closeVideoReview();
    void refreshVideoReview();
    void showVideoMenu();
    void showVideoMenu(const std::vector<VideoCamera>& cameras, const juce::String& diagnostic);
    void showCameraMicrophoneMenu();
    void selectVideoCamera(const VideoCamera& camera, VideoAudio audio);
    void refreshCameraPreview();
    void openCameraFullscreen();
    void selectFolder();
    void showExportMenu();
    void showCustomVideoExport(Recorder::Take selected);
    void showCustomVideoExport(Recorder::Take selected, const VideoDelivery& previous);
    void chooseVideoOutput(const Recorder::Take& selected, const VideoDelivery& settings, const juce::String& name);
    void showReampMenu();
    void startReamp(bool replayAutomation = false);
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
    juce::PropertiesFile preferences;
    juce::File destination;
    juce::TextButton record { "Record" }, pause { "Pause" }, stop { "Stop" }, play { "Play" };
    juce::TextButton folder { "Choose folder" }, reveal { "Show take files" }, refresh { "Refresh" };
    juce::TextButton exportButton { juce::String::fromUTF8("Export…") };
    juce::TextButton reampButton { juce::String::fromUTF8("Reamp…") };
    juce::TextButton videoButton { "Video off" };
    juce::TextButton cameraFullscreen { "Fullscreen" };
    juce::TextButton captureSettings { "Capture settings" };
    juce::TextButton timelineButton { "Timeline" };
    juce::TextButton mixerButton { "Mixer" };
    juce::ComboBox playbackSource, colourChoice, countIn, takeChoice;
    juce::Label colourLabel, countInLabel, takeLabel;
    juce::ToggleButton linkBacking { "Play backing with Record" };
    juce::ToggleButton savePracticeMix { "Save practice mix" };
    juce::ToggleButton saveBackingTrack { "Save backing stem" };
    juce::Label status, elapsed, path;
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache cache { 6 };
    juce::AudioThumbnail dryWave { 256, formats, cache }, wetWave { 256, formats, cache }, alternateWave { 256, formats, cache };
    juce::AudioThumbnail backingWave { 256, formats, cache }, microphoneWave { 256, formats, cache };
    RecordingWaveform::Preview liveWaveform;
    juce::File previewTake;
    std::vector<Recorder::Take> savedTakes;
    std::vector<juce::File> reampVersions;
    std::vector<SessionReamp> sessionReamps;
    std::optional<Recorder::Take> take;
    TakeEdit takeEdit;
    std::vector<TakeEdit> undoEdits, redoEdits;
    unsigned editRevision = 0;
    double auditionPosition = 0.0;
    bool readingEdit = false, writingEdit = false, zoomToEdit = false;
    juce::File thumbnailSource;
    std::vector<juce::Image> timelineThumbnails;
    bool showAllTracks = false;
    struct PreviewWindow { int second = -1; juce::Image frames; };
    std::array<PreviewWindow, 2> reviewWindows;
    int reviewRequest = -1;
    int displayedReviewFrame = -1;
    unsigned reviewRevision = 0;
    bool reviewingVideo = false;
    juce::Image reviewFrame;
    VideoAudio savedVideoAudio = VideoAudio::processed;
    int savedVideoLatencySamples = 0;
    std::optional<VideoOptions> videoOptions;
    std::vector<CameraMode> cameraModes;
    std::shared_ptr<CameraPreview> cameraPreview;
    CameraPreview::Snapshot displayedPreview;
    juce::File latestSeen, pendingSelection, lastExport, lastReamp, pendingReampSelection;
    std::unique_ptr<juce::FileChooser> chooser, outputChooser;
    juce::Rectangle<int> panel, heading, cameraArea, dryLane, wetLane;
    juce::Rectangle<int> thumbnailLane, backingLane, microphoneLane;
    std::optional<Recorder::State> displayedState;
    juce::String pendingOutputNotice;
    std::shared_ptr<AudioExportState> audioExport;
    unsigned reampScanRevision = 0;
    int auditionItem = processedItem;
    int captureBits = 24;
    bool saveDry = true, saveProcessed = true, saveInputGainDI = false;
    bool displayedReady = false;
    bool displayedVideoActive = false;
    bool scanning = false, scanRequested = false, scanningReamps = false, writingOutput = false;
    bool exportingSavedVideo = false;
    bool mirrorCamera = false;
    bool readingCameras = false, readingCaptureSettings = false, readingCameraModes = false;
    juce::ThreadPool fileJobs { 2 };
};
} // namespace cyfrin::ui
