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
class RecorderView final : public juce::Component, private juce::MultiTimer, private juce::ScrollBar::Listener,
                           public juce::FileDragAndDropTarget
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
    /// Start a review timeline pan, resize the camera panel, or seek the selected take.
    void mouseDown(const juce::MouseEvent& event) override;
    /// Move the review time window or resize the camera panel as the pointer moves.
    void mouseDrag(const juce::MouseEvent& event) override;
    /// Indicate the active pan or the camera panel's resize handle.
    void mouseMove(const juce::MouseEvent& event) override;
    /// Commit the last pointer position and release the pan or resize gesture.
    void mouseUp(const juce::MouseEvent& event) override;
    /// Route the vertical, horizontal, and combined wheel gestures in Takes & Video.
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    /// Accept one supported audio file for the arrangement or backing player when capture is idle.
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    /// Import onto the project timeline or load into Practice, based on where the file was dropped.
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    /// Stop capture or cancel a saved-video export on the message thread.
    /// @return True once the writer has finished and completed project audio has been placed.
    bool prepareForQuit();
    /// Return to Studio after loading an arrangement track's saved rig for editing.
    std::function<void()> onEditRigInStudio;
    /// Report a user-selected, 1-based waveform palette ID on the message thread.
    std::function<void(int)> onWaveformColourChange;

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
    /// Take interval in seconds used to map between timeline coordinates and playback position.
    struct TimelineRange
    {
        double start, end;
        double length() const noexcept { return end - start; }
    };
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
    /// Poll transport and writer progress independently on the message thread, including long file syncs.
    void timerCallback();
    /// Scope the Recorder action queue and Learn session to the visible workspace.
    void updateMidiSession();
    /// Build MIDI Learn and removal commands for the Recorder settings menu.
    juce::PopupMenu midiMenu();
    /// Dispatch deferred MIDI commands through the enabled controls on the message thread.
    void processMidiActions();
    /// Move through the newest-first take library using the same selection path as its chooser.
    void stepSavedTake(int direction);
    /// Collect the current capture options and submit a start request to the Recorder.
    void startTake();
    /// Group capture and MIDI settings under the shared transport button.
    void showSettingsMenu();
    void showCaptureSettings();
    void saveCapturePreferences();
    void chooseRecoveryFolder();
    /// Open the mixer for the active Recorder timeline.
    void showMixer();
    /// Offer take edits and persist a waveform height chosen through the menu.
    void showTimelineMenu();
    /// Append edits, history, and the saved visibility toggle for additional take stems.
    void appendTakeEditActions(juce::PopupMenu& menu);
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
    /// Switch takes on the message thread and invalidate the previous audition files and durations.
    void setTake(std::optional<Recorder::Take> selected);
    /// Choose an existing render and validate its channel count, rate and tail length on the file worker.
    void locateReamp();
    void noteReampVersion(const juce::File& takeFolder, const juce::File& file, bool sessionOnly);
    void requestReampScan();
    /// Load linked renders and durations off the message thread. Ignore results for a superseded selection.
    void scanReamps();
    /// Refresh available original and alternate stems for the selected take.
    void rebuildAuditionChoices(const juce::File& preferred);
    /// Replace the audition source with the currently selected take or alternate stem.
    void updateAuditionSource();
    juce::File auditionFile() const;
    juce::File selectedAlternate() const;
    /// Return the selected version's padding from the latest worker scan without reopening audio on the UI thread.
    double selectedTailSeconds() const noexcept;
    void showMessage(juce::String message);
    /// Stop playback and jump to the start or end of the active Recorder timeline.
    void jumpToBoundary(bool toEnd);
    bool showsLiveTimeline() const;
    /// Bound the time axis by the chosen take, its reamp tail, or the growing capture.
    TimelineRange fullTimelineRange(bool live) const;
    /// Restrict the view to valid audio time while retaining its requested span.
    TimelineRange timelineRange(bool live) const;
    /// Read the current capture or audition playhead in seconds on the message thread.
    double timelinePlayhead(bool live) const;
    /** Scale the visible take interval without changing audition position.
        @param factor Zoom multiplier. Values above one narrow the visible interval.
        @param pointerFraction Optional normalized distance from the left of the waveform area.
    */
    void zoomTakeTimeline(double factor, std::optional<double> pointerFraction = {});
    /// Calculate the next visible span in seconds, with no value at Fit.
    std::optional<double> nextTakeTimelineSpan(bool live, double factor) const;
    /// Apply the requested span around the playhead or pointer, or restore Fit.
    void applyTakeTimelineSpan(bool live, std::optional<double> span, std::optional<double> pointerFraction);
    /// Reset the current Takes & Video timeline to its full extent.
    void fitTakeTimeline();
    /// Update the scrollbar in seconds and the availability of the Takes & Video controls.
    void updateTakeZoomControls();
    /// Resize the Takes & Video lane stack around a pointer position in component logical pixels.
    void zoomTakeLanes(int direction, int pointerY);
    /// Resize time and lanes together, restoring both prior scales when retracing a step.
    void zoomTakeBoth(int direction, double pointerFraction, int pointerY);
    /// Apply a lane height while keeping the pointed track in view.
    void applyTakeLaneHeight(int height, int pointerY);
    /// Position the Takes & Video lanes inside the vertically scrollable area.
    void layoutTakeLanes();
    /// Move the visible time range to the requested start in seconds and synchronize its scrollbar.
    void panTakeTimeline(double start);
    /// Pan the Takes & Video timeline horizontally in seconds or vertically in logical pixels.
    void scrollBarMoved(juce::ScrollBar* bar, double start) override;
    /// Draw the saved source over the selected time span, including the shaded trim margins.
    void drawWaveform(juce::Graphics& graphics, juce::Rectangle<int> area, const juce::String& caption,
                      juce::AudioThumbnail& thumbnail, TimelineRange range, bool dry);
    /// Draw the message-thread snapshot of recorded peaks over the visible interval in seconds.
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
    IconButton takeActions { "Take files", IconButton::Icon::folder };
    juce::TextButton exportButton { juce::String::fromUTF8("Export…") };
    juce::TextButton arrangementTab { "Arrangement" }, reviewTab { "Takes & Video" };
    std::unique_ptr<RecordingProjectView> projects;
    juce::TextButton reampButton { juce::String::fromUTF8("Reamp…") };
    IconButton videoButton { "Video off", IconButton::Icon::videoOff };
    IconButton previewToggle { "Hide preview", IconButton::Icon::panelRight };
    juce::TextButton cameraFullscreen { "Fullscreen" };
    IconButton captureSettings { "Recorder settings", IconButton::Icon::settings };
    juce::TextButton timelineButton { "Take options" };
    juce::TextButton takeZoomIn { "+" }, takeZoomOut { juce::String::fromUTF8("−") }, takeFit { "Fit" };
    juce::ScrollBar takeTimelineScroll { false };
    juce::ScrollBar takeTrackScroll { true };
    IconButton mixerButton { "Mixer", IconButton::Icon::mixer };
    juce::TextButton addTakeToArrangement { "Add to Arrangement" };
    juce::ComboBox playbackSource, takeChoice;
    juce::Value colourSelection;
    juce::Label status, elapsed;
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache cache { 6 };
    juce::AudioThumbnail dryWave { 256, formats, cache }, wetWave { 256, formats, cache }, alternateWave { 256, formats, cache };
    juce::AudioThumbnail backingWave { 256, formats, cache }, microphoneWave { 256, formats, cache };
    RecordingWaveform::Preview liveWaveform;
    juce::File previewTake;
    std::vector<Recorder::Take> savedTakes;
    std::vector<juce::File> reampVersions;
    std::vector<int> reampTails;
    std::vector<SessionReamp> sessionReamps;
    std::optional<Recorder::Take> take;
    TakeEdit takeEdit;
    std::vector<TakeEdit> undoEdits, redoEdits;
    unsigned editRevision = 0;
    double auditionPosition = 0.0;
    bool readingEdit = false, writingEdit = false;
    /// Display scales before a combined zoom-in step. An empty time span represents Fit.
    struct CombinedTakeZoomStep
    {
        std::optional<double> timeSpan;
        int laneHeight;
        bool operator==(const CombinedTakeZoomStep&) const = default;
    };
    std::vector<CombinedTakeZoomStep> combinedTakeZoomHistory;
    std::optional<TimelineRange> takeZoom, liveZoom;
    std::optional<double> takePanStart; // Visible start in seconds when the middle-button drag began.
    juce::File thumbnailSource;
    std::vector<juce::Image> timelineThumbnails;
    bool showAllTracks = true, previewExpanded = true;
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
    juce::Rectangle<int> heading, cameraArea, cameraDivider, timelineArea, timelineRuler, dryLane, wetLane, takeSetup;
    juce::Rectangle<int> thumbnailLane, backingLane, microphoneLane, takeTrackArea;
    int takeLaneHeight = 0, minimumTakeLaneHeight = 0, takeTrackOffset = 0, takeWaveformHeight = 1;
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
