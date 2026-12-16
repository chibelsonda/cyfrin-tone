#pragma once

#include "features/recorder/CameraPreview.h"
#include "features/recorder/ReampLibrary.h"
#include "features/recorder/TakeExport.h"
#include "ui/components/practice/PracticeView.h"
#include "ui/controls/IconButton.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>

namespace cyfrin { class AudioFilePlayer; }

namespace cyfrin::ui
{
class RecordingProjectView;
/// Hosts project arrangement and performance takes in one standalone Recorder and routes their shared transport.
class RecorderView final : public juce::Component, private juce::MultiTimer, public juce::FileDragAndDropTarget
{
public:
    /// Bind the processor-owned Recorder and players to message-thread controls.
    RecorderView(Processor& processor, const juce::Value& colour);
    ~RecorderView() override;
    /// Draw the selected take and camera preview alongside the project child when visible.
    void paint(juce::Graphics& graphics) override;
    /// Lay out the common controls around either timeline and the optional camera and backing panes.
    void resized() override;
    /// Scope MIDI, camera preview, and playback to the visible Recorder workspace.
    void visibilityChanged() override;
    /// Route shortcuts through the visible timeline and its enabled transport controls.
    bool keyPressed(const juce::KeyPress& key) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    /// Accept one supported audio file for the arrangement or backing player when capture is idle.
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    /// Import onto the project timeline or load into Practice, based on where the file was dropped.
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    /// Return to Studio after loading an arrangement track's saved rig for editing.
    std::function<void()> onEditRigInStudio;

private:
    class FullscreenCamera;
    /// Switch the visible timeline and pause its departing player on the message thread.
    /// @return Whether the switch was allowed by the shared capture and edit state.
    bool showArrangement(bool show);
    /// Transfer the loaded Practice source into the arrangement at its playhead.
    void addBackingToArrangement();
    /// Return the automatic session library under the chosen recordings folder.
    juce::File sessionsFolder() const;
    /// Restore the last backing source when Practice has not loaded a track.
    void restoreBacking();
    /// Apply playback and capture state to the shared transport icons and accessible labels.
    void updateTransportButtons(bool recording, bool paused, bool pausingPlayback,
                                bool canPause, bool canStop, bool exportingVideo);
    /// Identifies which saved-take action needs an output location.
    enum class OutputAction { exportStems, reamp };
    enum AuditionItem { dryItem = 1, processedItem, practiceMixItem, backingItem, microphoneItem, cameraMicItem,
                        inputGainItem, locateItem, firstReampItem };
    using OutputJob = std::function<TakeFileResult(const juce::File&, const ExportControl&)>;
    struct SessionReamp { juce::File takeFolder, file; };
    /// Visible take interval used to map between timeline coordinates and playback position.
    struct TimelineRange { double start, end; };
    struct AudioExportState
    {
        /// The action owns the corresponding cancel button for the duration of the worker job.
        explicit AudioExportState(OutputAction jobAction) : action(jobAction) {}
        const OutputAction action;
        std::atomic<float> progress { 0.0f };
        std::atomic<bool> cancelRequested { false };
    };

    enum TimerId { transportTimer, cameraTimer, midiTimer };
    void timerCallback(int id) override;
    /// Refresh Recorder controls, status, and the visible transport on the message thread.
    void timerCallback();
    /// Scope the Recorder action queue and Learn session to the visible workspace.
    void updateMidiSession();
    /// Offer MIDI Learn and removal for each Recorder footswitch action.
    void showMidiMenu();
    /// Dispatch deferred MIDI commands through the enabled controls on the message thread.
    void processMidiActions();
    /// Move through the newest-first take library using the same selection path as its chooser.
    void stepSavedTake(int direction);
    /// Collect the current capture options and submit a start request to the Recorder.
    void startTake();
    void showCaptureSettings();
    void saveCapturePreferences();
    void chooseRecoveryFolder();
    /// Open the mixer for the active Recorder timeline.
    void showMixer();
    void showTimelineMenu();
    void showTakeEditDialog();
    void showTrackGainDialog();
    TakeTrack auditionTrack() const noexcept;
    /// Apply edited timing or gain and refresh the affected playback and timeline state.
    void applyTakeEdit(const TakeEdit& edit, int historyStep = 0);
    /// Load trim and gain data for the selected saved take.
    void loadSelectedEdit();
    /// Queue decoding for the selected take's visible timeline.
    void requestTimelineThumbnails();
    /// Open inline playback for a saved take and start the review timing updates.
    void startVideoReview();
    void closeVideoReview();
    void refreshVideoReview();
    void showVideoMenu();
    void showVideoMenu(const std::vector<VideoCamera>& cameras, const juce::String& diagnostic);
    void showCameraMicrophoneMenu();
    /// Apply the selected camera and request its available preview modes.
    void selectVideoCamera(const VideoCamera& camera, VideoAudio audio);
    /// Update the camera worker request from the current view and camera selection.
    void refreshCameraPreview();
    /// Copy the latest camera snapshot to the preview display on the message thread.
    void updateCameraFrame();
    /// Expand the camera panel within Recorder and make the exit controls available.
    void openCameraFullscreen();
    /// Return to the timeline and restore the normal preview layout.
    void closeCameraFullscreen();
    void selectFolder();
    /// Offer library actions and copy the selected raw stem to the open project.
    void showTakeActions();
    /// Edit the saved take's library label independently of its audio and path.
    void renameTake(Recorder::Take selected);
    /// Confirm a move to Trash for a saved take whose files are outside a project.
    void trashTake(Recorder::Take selected);
    /// Run a saved-take edit on the file worker and refresh selection after completion.
    void editSavedTake(std::function<TakeFileResult()> edit, juce::String success);
    void showExportMenu();
    void showCustomVideoExport(Recorder::Take selected);
    void showCustomVideoExport(Recorder::Take selected, const VideoDelivery& previous);
    void chooseVideoOutput(const Recorder::Take& selected, const VideoDelivery& settings, const juce::String& name);
    void showReampMenu();
    /// Snapshot the selected source and rig, then queue an offline reamp.
    /// Reamp with the current Studio rig or with the take's saved rig and recorded changes.
    void startReamp(bool replayAutomation = false);
    void chooseOutputFolder(const juce::File& takeFolder, OutputAction action, OutputJob job);
    void finishOutput(OutputAction action, const juce::File& takeFolder, TakeFileResult result);
    /// Queue a recording-folder scan and discard stale results after folder or selection changes.
    void requestTakeScan();
    void updateSavedTakes(std::vector<Recorder::Take> takes);
    void setTake(std::optional<Recorder::Take> selected);
    void locateReamp();
    void noteReampVersion(const juce::File& takeFolder, const juce::File& file, bool sessionOnly);
    void requestReampScan();
    void scanReamps();
    /// Refresh available original and alternate stems for the selected take.
    void rebuildAuditionChoices(const juce::File& preferred);
    /// Replace the audition source with the currently selected take or alternate stem.
    void updateAuditionSource();
    juce::File auditionFile() const;
    juce::File selectedAlternate() const;
    void showMessage(juce::String message);
    /// Stop playback and jump to the start or end of the active Recorder timeline.
    void jumpToBoundary(bool toEnd);
    bool showsLiveTimeline() const;
    TimelineRange timelineRange(bool live) const;
    void drawWaveform(juce::Graphics& graphics, juce::Rectangle<int> area, const juce::String& caption,
                      juce::AudioThumbnail& thumbnail, TimelineRange range, bool dry);
    void drawLiveWaveform(juce::Graphics& graphics, juce::Rectangle<int> area, TimelineRange range, bool dry);

    Processor& processor;
    Recorder& recorder;
    AudioFilePlayer& player;
    PracticeSession& practice;
    PracticeView backing;
    juce::PropertiesFile preferences;
    juce::File destination;
    IconButton record { "Record", IconButton::Icon::record, true };
    IconButton pause { "Pause", IconButton::Icon::pause }, stop { "Stop", IconButton::Icon::stop };
    IconButton play { "Play", IconButton::Icon::play };
    IconButton goToStart { "Go to start", IconButton::Icon::skipToStart };
    IconButton goToEnd { "Go to end", IconButton::Icon::skipToEnd };
    IconButton takeActions { "Files", IconButton::Icon::folder, true };
    juce::TextButton exportButton { juce::String::fromUTF8("Export…") };
    juce::TextButton projectButton { "Project" }, timelineChoice { "Review take" }, midiButton { "MIDI" };
    std::unique_ptr<RecordingProjectView> projects;
    juce::TextButton reampButton { juce::String::fromUTF8("Reamp…") };
    IconButton videoButton { "Video off", IconButton::Icon::videoOff, true };
    juce::TextButton previewToggle { "Hide preview" };
    juce::TextButton cameraFullscreen { "Fullscreen" };
    IconButton captureSettings { "Settings", IconButton::Icon::settings, true };
    juce::TextButton timelineButton { "Edit take" };
    juce::TextButton mixerButton { "Mixer" };
    juce::TextButton addBacking { "Add backing track" }, backingControls { "Backing controls" };
    juce::TextButton addBackingLane { "Add to Arrangement" };
    juce::ToggleButton playBackingWithRecord { "Play with Record" };
    juce::ComboBox playbackSource, takeChoice;
    juce::Value colourSelection;
    juce::Label status, elapsed, takeLabel, backingName;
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
    bool showAllTracks = true, backingExpanded = false, backingLoaded = false, previewExpanded = true;
    struct PreviewWindow { int second = -1; juce::Image frames; };
    std::array<PreviewWindow, 2> reviewWindows;
    int reviewRequest = -1;
    int displayedReviewFrame = -1;
    unsigned reviewRevision = 0;
    bool reviewingVideo = false, arrangementVisible = true;
    juce::Image reviewFrame;
    VideoAudio savedVideoAudio = VideoAudio::processed;
    int savedVideoLatencySamples = 0;
    std::optional<VideoOptions> videoOptions;
    std::vector<CameraMode> cameraModes;
    std::shared_ptr<CameraPreview> cameraPreview;
    CameraPreview::Snapshot displayedPreview;
    std::unique_ptr<FullscreenCamera> fullscreenPreview;
    juce::File latestSeen, pendingSelection, lastExport, lastReamp, pendingReampSelection, rememberedBacking;
    std::unique_ptr<juce::FileChooser> chooser, outputChooser;
    juce::Rectangle<int> heading, cameraArea, cameraDivider, timelineArea, timelineRuler, dryLane, wetLane;
    juce::Rectangle<int> thumbnailLane, backingLane, microphoneLane;
    std::optional<Recorder::State> displayedState;
    juce::String pendingOutputNotice, displayedProjectNotice;
    std::shared_ptr<AudioExportState> audioExport;
    unsigned reampScanRevision = 0;
    int auditionItem = processedItem;
    int captureBits = 24, countIn = 1, cameraWidth = 0, cameraDragStart = 0;
    bool saveDry = true, saveProcessed = true, saveInputGainDI = false;
    bool savePracticeMix = false, saveBackingTrack = false, resizingCamera = false;
    bool displayedReady = false;
    bool displayedVideoActive = false;
    bool displayedLiveTimeline = false;
    bool scanning = false, scanRequested = false, scanningReamps = false, writingOutput = false;
    bool exportingSavedVideo = false;
    bool mirrorCamera = false;
    bool readingCameras = false, readingCaptureSettings = false, readingCameraModes = false;
    juce::ThreadPool fileJobs { 2 };
};
} // namespace cyfrin::ui
