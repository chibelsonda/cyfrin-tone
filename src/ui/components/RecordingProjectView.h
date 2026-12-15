#pragma once

#include "features/recorder/Recorder.h"
#include "features/recorder/ProjectRecording.h"
#include "ui/controls/IconButton.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <functional>
#include <map>

namespace cyfrin { class Processor; class ProjectPlayback; }

namespace cyfrin::ui
{
/// Arrangement controls and state embedded below the shared Recorder transport.
class RecordingProjectView final : public juce::Component
{
public:
    /// State displayed by the Recorder's shared transport while a song is open.
    struct Transport
    {
        juce::String notice;
        double seconds = 0.0;
        bool canRecord = false, canPlay = false, canPause = false, canStop = false;
        bool playing = false, recording = false, paused = false;
    };

    /// Bind the standalone processor and resolve the session library when opening new projects.
    /// @param owner Standalone processor that owns playback and capture.
    /// @param locateSessions Callable that returns the current projects folder on the message thread.
    RecordingProjectView(Processor& owner, std::function<juce::File()> locateSessions);
    ~RecordingProjectView() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    /// Handle project edit and navigation keys after Recorder has checked keyboard focus.
    bool handleShortcut(const juce::KeyPress& key);

    /// Open project creation, loading, and editing actions from the Recorder toolbar.
    void showProjectMenu(juce::Component& anchor);
    /// Open a dated, automatically saved session in the library with an armed Guitar track.
    /// @return Whether the new project was saved and installed in the arrangement.
    bool createNewProject();
    bool hasProject() const;
    /// Allow Recorder to change timelines once capture and transport preparation are complete.
    bool canSwitchTimeline() const;
    /// Called on the message thread after a project has loaded successfully.
    std::function<void()> onProjectOpened;
    /// Return project time, status, and command availability for the shared Recorder buttons.
    Transport transport() const;
    /// Advance project UI state from the Recorder's message-thread timer.
    void tick();
    /// Check whether the arrangement can accept a single supported file, including before a session is started.
    bool acceptsAudioDrop(const juce::StringArray& files);
    /// Record from the playhead. With no project open, save a new session and arm its guitar track first.
    void recordAtPlayhead();
    /// Start arrangement playback at the playhead without arming capture.
    void playFromPlayhead();
    /// Pause or resume an overdub, or hold arrangement playback at the current sample.
    void pauseTransport();
    /// Finalize capture or stop playback and return to the project start.
    void stopAndRewind();
    /// Toggle the saved loop region while transport is stopped.
    void toggleLoopPlayback();
    /// Arm or disarm the selected recordable lane while transport is stopped.
    void toggleSelectedTrackArm();
    /// Tap the project tempo in monotonic milliseconds while transport is stopped.
    void tapProjectTempo(double timeMs);
    /// Show or hide the live track and master mixer beneath the project timeline.
    void toggleMixer();

    /// Copy audio into the selected lane or a new audio lane on a worker.
    void importAudio(const juce::File& source);
    /// Check whether a new backing lane can be created in the current or a new arrangement.
    bool canAddBacking() const;
    /// Choose a backing file for direct import, without routing it through the Practice player.
    void chooseBacking();
    /// Add the source on its own backing lane at the playhead, creating a session if needed.
    void addBacking(const juce::File& source);
    /// Pause an audition when leaving Recorder. An in-progress take keeps its transport.
    void suspendPreview();

private:
    class Timeline;
    class Mixer;
    enum class Start { none, play, record, punch, loopRecord };
    /// Identifies a take submission until the Recorder worker hands back the finalized stems.
    struct PendingTake
    {
        juce::File previous;
        ProjectRecording placement;
        int track;
        bool punch = false;
    };
    using FileAction = std::function<void(const juce::File&)>;
    using ExportAction = std::function<juce::Result(const RecordingProject&, const ExportControl&)>;

    /// Cross-thread export state. Recorder reads progress and requests cancellation on the message thread.
    struct ExportJob
    {
        std::atomic<float> progress { 0.0f };
        std::atomic<bool> canceled { false };
    };

    /// Open a modal file picker and apply the selection only while this component exists.
    void choose(juce::String title, juce::File initial, juce::String patterns, int flags, FileAction action);
    /// Look for unplaced project journals after loading or a failed save.
    void scanRecoveries();
    /// Recover and publish the selected take off the audio thread.
    void restoreRecording(ProjectRecovery recovery);
    void showTrackMenu();
    void showClipMenu();
    void showTimelineMenu();
    void showClipSettings();
    void showTrackSettings(int track);
    void showProjectSettings();
    /// Open a folder picker for a user-named project outside the automatic session workflow.
    void chooseProjectFolder();
    void chooseExistingProject();
    /// Save a new project in an unused folder and arm its default guitar track for automatic sessions.
    bool createProject(const juce::File& folder, bool quickStart = false);
    /// Install a validated manifest and notify the Recorder to display its arrangement.
    void openProject(const juce::File& manifest);
    /// Reset transport, selection and edit history when replacing the active arrangement on the message thread.
    void installProject(RecordingProject next, const juce::String& message);
    /// Stop audition, commit mixer edits, and release the open arrangement.
    void closeProject();
    /// Check that no cross-thread operation still uses the current project.
    bool canChangeProject() const;
    /// Choose source audio for import at the project playhead on the selected lane.
    void importWithChooser();
    /// Import audio with the generic selected-lane behavior or a dedicated backing lane.
    void importAudio(const juce::File& source, ProjectTrackRole role);
    /// Offer stereo formats and aligned stems for the full project or current loop region.
    void showExportMenu();
    /// Confirm which rig assets may be shared, then export the arrangement to a new project folder.
    void choosePortableProjectExport();
    /// Pick an output file and render a stereo mix using the chosen format and sample range.
    void exportMix(int bits, bool flac = false, std::optional<ProjectLoop> range = std::nullopt);
    /// Pick a destination for aligned stems and render the requested sample range.
    void exportStems(std::optional<ProjectLoop> range = std::nullopt);
    /// Run a project export on the file worker and report completion to the shared Recorder.
    void startExport(ExportAction action, juce::String success);
    void relinkClip();
    void reampClip();
    /// Resolve the saved rig's portable assets on the file worker before restoring the Studio rig.
    void loadTrackRig(int index);
    void selectTrack(int track, int clip = -1);
    /// Move selection by one lane and bring it into the visible vertical scroll range.
    void stepTrack(int direction);
    /// Scroll a programmatically selected lane into view without moving the horizontal playhead.
    void scrollToTrack(int track);
    /// Change horizontal magnification or return to the start at fit zoom.
    void setTimelineZoom(int level);
    /// Resolve the current clip selection after validating both lane and clip indices.
    const ProjectClip* selectedProjectClip() const;
    /// Split the selected clip at the project playhead, respecting the existing fade boundaries.
    void splitSelectedClip();
    /// Append a new edit of the same audio source and select it after the project save succeeds.
    void insertClipCopy(ProjectClip clip, std::int64_t start, const juce::String& message);
    void toggleArm(int track);
    /// Check whether the track's hardware input is currently enabled.
    bool inputAvailable(int track) const;
    /// Toggle software monitoring without changing arming, capture gain, or the recording source.
    void toggleInputMonitor(int track);
    /// Publish only the armed project lanes while the arrangement is visible or capturing.
    void updateInputMonitor();
    void seek(std::int64_t frame);
    /// Snapshot the arrangement and open its audio sources on the worker, starting before the punch when enabled.
    void cue(Start action);
    /// Start the writer after read-ahead and save placement at the punch boundary, separate from the playback cue.
    void beginTake(Start action);
    /// Place the completed stems using the submitted position and starting latency.
    void finishTake();
    void stopTransport(bool rewind);
    bool canEdit() const;
    bool canEditMixer() const;
    /// Publish the new channel values immediately. Persist one undo step after a fader gesture or series of edits.
    void editMixer(int track, ProjectTrackMix settings);
    /// Toggle the arrangement limiter, publish the live setting, and include it in the next mixer undo step.
    void toggleMasterProtection();
    bool flushMixerEdits();
    void saveProjectSettings();
    void rememberEdit(RecordingProject previous);
    /// Publish a validated manifest before replacing the visible arrangement and updating history.
    bool change(RecordingProject next, const juce::String& message);
    void undo(bool redo);
    /// Retain existing thumbnail workers for clips that still reference the same source.
    void reloadThumbnails();
    void refresh();
    void report(juce::String message);
    std::int64_t visibleFrames() const noexcept;

    Processor& processor;
    Recorder& recorder;
    ProjectPlayback& playback;
    const std::function<juce::File()> sessionsDirectory;
    RecordingProject project;
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache thumbnailCache { 96 };
    std::map<juce::String, std::unique_ptr<juce::AudioThumbnail>> thumbnails;
    std::vector<RecordingProject> history, redoHistory;
    std::vector<ProjectRecovery> recoveries;
    std::unique_ptr<Timeline> timeline;
    std::unique_ptr<Mixer> mixer;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ThreadPool jobs { 1 };
    juce::Viewport viewport;

    juce::TextButton add { "Add track" }, import { "Import audio" };
    juce::TextButton clips { "Clip" }, timelineMenu { "Timeline" }, fit { "Fit" }, zoom { "+" }, exportButton { "Export mix" };
    juce::Label title, emptyTitle;
    juce::TextButton newProject { "New project" };
    IconButton open { "Open project...", IconButton::Icon::folder, true };
    juce::String notice;
    std::shared_ptr<ExportJob> exportJob;
    Start starting = Start::none;
    std::optional<PendingTake> pending;
    std::optional<double> lastTempoTap;
    std::optional<ProjectClip> copiedClip; // The source path is relative to the currently open project.
    std::optional<RecordingProject> mixBefore;
    ProjectInputMonitorMix publishedInputMonitor;
    double mixerSaveDue = 0; // JUCE monotonic milliseconds, or zero when no save is scheduled.
    bool working = false, cueLoading = false;
    unsigned cueRevision = 0;
    int selectedTrack = -1, selectedClip = -1, armed = -1, secondArmed = -1, zoomLevel = 1;
    std::int64_t cursor = 0;
};
} // namespace cyfrin::ui
