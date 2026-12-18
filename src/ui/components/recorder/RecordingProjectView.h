#pragma once

#include "features/recorder/Recorder.h"
#include "features/recorder/ProjectRecording.h"
#include "ui/controls/IconButton.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <functional>
#include <map>

namespace cyfrin { class Processor; class ProjectPlayback; struct ReampRig; struct ToneComparison; }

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
        bool canRecord = false, canPlay = false, canPause = false, canStop = false;
        bool playing = false, recording = false, paused = false;
    };

    /// Bind the standalone processor and resolve the session library when opening new projects.
    /// @param owner Standalone processor that owns playback and capture.
    /// @param locateSessions Callable that returns the current projects folder on the message thread.
    /// @param settings Optional Recorder preferences. They outlive this view and store the recent project list.
    RecordingProjectView(Processor& owner, std::function<juce::File()> locateSessions, juce::PropertiesFile* settings = nullptr);
    ~RecordingProjectView() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    /// Handle project edit and navigation keys after Recorder has checked keyboard focus.
    bool handleShortcut(const juce::KeyPress& key);

    /// Edit the saved capture format, stems, and timing settings of the open arrangement.
    void showProjectSettings();
    /// Open a dated, automatically saved session in the library with an armed Guitar track.
    /// @return Whether the new project was saved and installed in the arrangement.
    bool createNewProject();
    /// Built-in starting arrangements. Inputs are suggestions only and always start disarmed.
    enum class Template { solo, rhythm, vocal };
    /// Create a new library session at the device rate without replacing the current session on failure.
    bool createFromTemplate(Template layout);
    /// Select a neighboring loop pass for the focused clip as one undoable MIDI edit.
    void stepLoopPass(int direction);
    /// Rate the selected take on the message thread. Repeating a rating removes it.
    void rateTake(ProjectClip::Review rating);
    /// Start a new loop under the existing transport and commit the muted prior passes only after success.
    void retryLoop();
    /// Add a timeline marker at the current playback position or stopped cursor.
    void dropMarker();
    bool hasProject() const;
    /// Allow Recorder to change timelines once capture and transport preparation are complete.
    bool canSwitchTimeline() const;
    /// Called on the message thread after a project has loaded successfully.
    std::function<void()> onProjectOpened;
    /// Switch to Studio after an explicit track-rig edit request has loaded its saved state.
    std::function<void()> onEditRigInStudio;
    /// Report writer progress and disable Stop while a project take finalizes.
    Transport transport() const;
    /// Format the current playhead as hours, minutes, seconds and milliseconds or musical bars and beats.
    juce::String clockText() const;
    /// Follow playback and capture on the message-thread timer. Report the writer's disk
    /// estimate during capture. The audio callback owns the stop boundary even if the UI stalls.
    void tick();
    /// Check whether the arrangement can accept a single supported file, including before a session is started.
    bool acceptsAudioDrop(const juce::StringArray& files);
    /// Record from the playhead. With no project open, save a new session and arm its guitar track first.
    void recordAtPlayhead();
    /// Start arrangement playback at the playhead without arming capture.
    void playFromPlayhead();
    /// Whether the shared transport can move the arrangement playhead without interrupting capture or a pending cue.
    bool canMovePlayhead() const;
    /// Stop audition and move the playhead to the project start or the end of its last clip on the message thread.
    void jumpToBoundary(bool toEnd);
    /// Pause or resume an overdub, or hold arrangement playback at the current sample.
    void pauseTransport();
    /// Finalize capture or stop playback and return to the project start.
    void stopAndRewind();
    /// Place a finalized take and stop any buffered playback or capture cue on the message thread before closing.
    /// @pre The Recorder writer has finished.
    void commitTakeBeforeQuit();
    /// Toggle the saved loop region while transport is stopped.
    void toggleLoopPlayback();
    /// Arm or disarm the selected recordable lane while transport is stopped.
    void toggleSelectedTrackArm();
    /// Tap the project tempo in monotonic milliseconds while transport is stopped.
    void tapProjectTempo(double timeMs);
    /// Show or hide the live track and master mixer beneath the project timeline.
    void toggleMixer();
    /// Report whether the docked mixer is currently expanded on the message thread.
    bool isMixerOpen() const noexcept;

    /// Copy audio into the selected lane or a new audio lane on a worker.
    void importAudio(const juce::File& source);
    /// Check whether a new backing lane can be created in the current or a new arrangement.
    bool canAddBacking() const;
    /// Add the source on its own backing lane at the playhead, creating a session if needed.
    void addBacking(const juce::File& source);
    /// Discard any idea buffer and pause the arrangement when leaving Recorder.
    /// An active take or explicit Studio DI loop keeps its transport.
    void suspendPreview();
    /// Stop a live DI or matched reamp audition before switching to a conflicting transport.
    void stopRigAudition();

private:
    class Timeline;
    class Mixer;
    enum class Start { none, play, record, punch, loopRecord, retry };
    static bool recordsLoop(Start action) { return action == Start::loopRecord || action == Start::retry; }
    /// Portable export preserves the identity. Local copies receive a new identity, and Save As opens its copy.
    enum class ProjectCopy { portable, duplicate, saveAs, templateOnly };
    /// Identifies a take submission until the Recorder worker hands back the finalized stems.
    struct PendingTake
    {
        juce::File previous;
        ProjectRecording placement;
        int track;
        bool punch = false, retry = false;
    };
    using FileAction = std::function<void(const juce::File&)>;
    using ExportAction = std::function<juce::Result(const RecordingProject&, const ExportControl&)>;

    /// Cross-thread render state. Recorder reads progress and requests cancellation on the message thread.
    struct ExportJob
    {
        /// Selected before dispatch so progress and cancellation identify the correct operation.
        enum class Task { delivery, reamp, freeze };
        Task task = Task::delivery;
        std::atomic<float> progress { 0.0f };
        std::atomic<bool> canceled { false };
    };

    /// Open a modal file picker and apply the selection only while this component exists.
    void choose(juce::String title, juce::File initial, juce::String patterns, int flags, FileAction action);
    /// Look for unplaced project journals after loading or a failed save.
    void scanRecoveries();
    /// Recover on a file worker, then open the copy and display the stream report on the message thread.
    void restoreRecording(ProjectRecovery recovery);
    void showTrackMenu();
    /// Offer edits for the selection from the toolbar or beside the pointer after a right click.
    void showClipMenu(std::optional<juce::Point<int>> screenPosition = {});
    /// Expose timeline display settings, time selection, markers, and loop and punch commands.
    void showTimelineMenu();
    /// Set a sample-anchored downbeat or remove an existing tempo and meter change at the cursor.
    void editTempoChange();
    void showClipSettings();
    /// Edit mixer, input, and rig capture settings for the identified lane or open its take and removal actions.
    void showTrackSettings(int track);
    /// Edit one sample-based level, balance and Hall send point or bypass the track envelope.
    void showAutomation(int index);
    /// Confirm removal of one lane while preserving its source audio files.
    void showRemoveTrack(const juce::String& trackId);
    /// Commit lane removal as one undo step and remap the remaining armed inputs.
    void removeTrack(const juce::String& trackId);
    /// List edits from recorded takes on the lane and audition individual clips without saving a mix change.
    void showTrackTakes(int index);
    /// Offer linked edits in either a track's history or the clip menu.
    juce::PopupMenu linkedTakeActions(const juce::String& take, const juce::String& name);
    /// Prompt before renaming or dropping a take from all Arrangement lanes.
    void showLinkedTakeEdit(const juce::String& take, const juce::String& name, bool remove);
    /// Edit the arrangement master gain, cut filters, and limiter ceiling as one saved setting change.
    void showMasterEffects();
    /// Edit a stereo subgroup's gain, balance, mute, and solo, with the same save debounce as track faders.
    void showGroupSettings(int group);
    /// Open a folder picker for a user-named project outside the automatic session workflow.
    void chooseProjectFolder();
    void chooseExistingProject();
    /// Save a new project in an unused folder and arm its default guitar track for automatic sessions.
    bool createProject(const juce::File& folder, bool quickStart = false);
    /// Install a validated manifest and notify the Recorder to display its arrangement.
    void openProject(const juce::File& manifest);
    /// Reset transport, selection and edit history when replacing the active arrangement on the message thread.
    void installProject(RecordingProject next, const juce::String& message);
    /// Add an absolute project manifest to the bounded, most-recent-first Recorder history.
    void rememberProject(const juce::File& manifest);
    /// Stop audition, commit mixer edits, and release the open arrangement.
    void closeProject();
    /// Check that no cross-thread operation still uses the current project.
    bool canChangeProject() const;
    /// Open creation, loading, and project management commands on the message thread.
    void showProjectMenu();
    /// Bind one visible guitar track to a stopped-transport dry ring or discard the current ring.
    void toggleIdea();
    /// Detach the ring on the message thread and publish a muted DI take after worker verification.
    void saveIdea();
    /// Offer selected-lane audio import and dedicated backing-lane sources.
    void showImportMenu();
    /// Choose source audio for import at the project playhead on the selected lane.
    void importWithChooser();
    /// Choose a backing file without routing it through the Practice player.
    void chooseBacking();
    /// Import audio with the generic selected-lane behavior or a dedicated backing lane.
    void importAudio(const juce::File& source, ProjectTrackRole role);
    /// Offer range-based mixdowns and stems, as well as a portable copy of the project.
    void showExportMenu();
    /// Open the bounded delivery table. Recheck all names on the worker before any output is created.
    void showExportBatch();
    /// Confirm which rig assets may be shared, then export the arrangement to a new project folder.
    void choosePortableProjectExport();
    /// Pick a new destination and make an independent project copy on the file worker.
    void chooseProjectCopy(ProjectCopy kind, bool includeExternalAssets);
    /// Pick an output file and render a mix of the requested range and optional group of tracks.
    void exportMix(int bits, bool flac = false, std::optional<ProjectLoop> range = std::nullopt,
                   ProjectMixExportOptions options = {}, std::vector<int> trackGroup = {});
    /// Choose mixdown settings for the full arrangement or a selected sample range.
    void chooseMixdownOptions(std::optional<ProjectLoop> range);
    /// Return tracks containing selected clips, or the focused track if the clip selection is empty.
    std::vector<int> selectedExportTracks() const;
    /// Choose the track scope and fader behavior for aligned stem export.
    void chooseStemOptions(std::optional<ProjectLoop> range);
    /// Pick a destination for aligned stems and render the requested sample range.
    void exportStems(std::optional<ProjectLoop> range = std::nullopt, ProjectStemExportOptions options = {});
    /// Run a project export on the file worker and call the optional completion on the message thread after success.
    void startExport(ExportAction action, juce::String success, std::function<void()> onSuccess = {});
    void relinkClip();
    /// Resolve the saved rig from the current lane or its linked guitar lane.
    juce::File savedClipRig() const;
    /// Resolve the DI source and optionally read an archived rig before rendering on the file worker.
    void reampClip(juce::File savedRig = {}, bool replayAutomation = false);
    /// Audition the selected DI through the live Studio controls, or stop the Recorder audition.
    void previewDI();
    /// Prepare matched phrases on a file worker, optionally substituting them in the arrangement mix.
    void compareReamp(bool pinned = false, bool inMix = false);
    /// Pin a Studio snapshot for this DI on the message thread without changing the live rig.
    void pinComparisonRig();
    /// Find the processed edit on the linked lane with the greatest overlap with the selected DI.
    const ProjectClip* linkedProcessedClip(const ProjectClip& dry) const;
    /// Render a new lane on a worker. A nonnegative compositeLane flattens that DI before processing.
    void renderReamp(ProjectClip clip, juce::File source, ReampRig rig, juce::MemoryBlock rigState, bool replayAutomation,
                     int compositeLane = -1);
    /// Show the available recall and save actions for the track's editable rig.
    void showTrackRigActions(int index);
    /// Resolve the saved rig before restoring it, optionally opening Studio on success.
    void loadTrackRig(int index, bool openStudio);
    /// Save the active Studio rig to a new asset and retain it for the track independently of later take snapshots.
    /// @param phrase If supplied, create a separate live playback lane for the selected mono DI.
    void saveTrackRig(int index, std::optional<ProjectClip> phrase = {});
    /// Render on a file worker and publish the verified pre-fader cache as one undoable edit.
    void freezeRig(int index);
    /// Set track focus and optionally preserve the current clip selection while dragging a group.
    void selectTrack(int track, int clip = -1, bool preserveSelection = false);
    /// Toggle a clip in the selection using its stable identity.
    void toggleClipSelection(int track, int clip);
    /// Resolve selected clip identities in track and clip order against the active arrangement.
    std::vector<std::pair<int, int>> selectedClipLocations() const;
    /// Include aligned take partners for timing edits while retaining explicit selection for deletion.
    std::vector<std::pair<int, int>> editLocations() const;
    /// Move the selected group by a common sample and track offset while preserving source regions.
    void moveSelectedClips(int anchorTrack, int anchorClip, int destinationTrack, std::int64_t destinationFrame);
    /// Zoom to the highlighted time range and scroll to its start.
    void fitTimeSelection();
    /// Move selection by one lane and bring it into the visible vertical scroll range.
    void stepTrack(int direction);
    /// Scroll a programmatically selected lane into view without moving the horizontal playhead.
    void scrollToTrack(int track);
    /** Zoom in logical pixels while preserving the screen position of the anchor when possible.
        @param factor Zoom multiplier. Values above one increase magnification.
        @param pointerX Pointer x in the timeline component, or no value to use the playhead.
    */
    void zoomTimeline(double factor, std::optional<int> pointerX = {});
    /// Calculate the next time scale in frames per logical pixel, with no value at Fit.
    std::optional<double> nextTimelineZoom(double factor) const;
    /// Apply a time scale while keeping the pointed sample in view, or restore Fit.
    void applyTimelineZoom(std::optional<double> scale, std::optional<int> pointerX);
    /// Fit the full arrangement in the viewport and scroll to its start.
    void fitTimeline();
    /// Keep the viewport's frame-to-pixel scale steady as the project grows during capture.
    void resizeTimeline();
    /// Return the available waveform width at fit zoom, excluding the track header.
    int fitTimelineWidth() const;
    /// Clamp the requested frames per logical pixel to fit zoom and the maximum timeline width.
    double timelineFramesPerPixel(double requested) const;
    /// Resize the track stack around a pointer position in timeline logical pixels.
    void zoomTrackLanes(int direction, int pointerY);
    /// Resize time and lanes together. A downward step can restore the previous pair of scales.
    void zoomBoth(int direction, juce::Point<int> pointer);
    /// Keep the pointed lane visible after resizing, using the pointer and viewport y before the change.
    void anchorTrackZoom(int pointerY, int previousHeight, int previousScrollY);
    /// Apply the lane height in logical pixels and peak display multiplier, saving when the project is editable.
    void setWaveformDisplay(int height, int scale);
    /// Return the effective waveform multiplier, including any view-only change made during transport.
    int waveformHeight() const noexcept;
    /// Return the chosen track height in logical pixels before it is fitted to the window.
    int requestedTrackLaneHeight() const noexcept;
    /// Return the usable arrangement height for a single track lane in logical pixels.
    int trackLaneHeightLimit() const noexcept;
    /// Return the effective track lane height in logical pixels, capped by the current view.
    int trackLaneHeight() const noexcept;
    /// Resolve the current clip selection after validating both lane and clip indices.
    const ProjectClip* selectedProjectClip() const;
    /// Split the selected clip at the project playhead, respecting the existing fade boundaries.
    void splitSelectedClip();
    /// An edit and its lane offset relative to the focused track when copied.
    struct ClipCopy { ProjectClip clip; ProjectTrackRole role; int laneOffset; };
    /// Capture active clips in arrangement order, retaining their sample positions and source offsets.
    std::vector<ClipCopy> captureClipSelection() const;
    /// Save a project-local copy of the selection for pasting at another point.
    void copySelectedClips();
    /// Copy the current selection after its last clip without replacing the clipboard.
    void duplicateSelectedClips();
    /// Append independent edits at the new start and focused lane in one undo step.
    void insertClipCopies(const std::vector<ClipCopy>& copies, std::int64_t start);
    /// Remove the selected edits and repair any affected loop-pass selections.
    void removeSelectedClips();
    /// Trim selected clips to their intersections with the highlighted time range in one undo step.
    void cropSelectedClips();
    /// Seek to the nearest marker strictly before or after the stopped playhead.
    void stepMarker(int direction);
    /// Toggle stopped capture arming. Arming a lane disarms any lane with overlapping input slots.
    void toggleArm(int track);
    /// Remove competing input assignments while leaving the requested lane armed.
    void disarmOverlaps(int track);
    /// Check whether a lane is armed for the next capture.
    bool isTrackArmed(int track) const noexcept;
    /// Prefer the armed rig lane as the take's main stem, or use the first armed raw lane.
    int primaryArmedTrack() const noexcept;
    /// Return the other armed rig track, or -1 when the primary rig is the only one.
    int secondArmedRig() const noexcept;
    /// Check whether the track's hardware input is currently enabled.
    bool inputAvailable(int track) const;
    /// Toggle software monitoring without changing arming, capture gain, or the recording source.
    void toggleInputMonitor(int track);
    /// Publish only the armed project lanes while the arrangement is visible or capturing.
    void updateInputMonitor();
    /// Prepare the second saved rig on the file worker when its active monitor source changes.
    void updateSecondMonitor(int input);
    /// Move the project cursor in sample frames and extend the zoomed view when needed.
    void seek(std::int64_t frame);
    /// Open an arrangement snapshot on the worker. Playback can isolate a clip or audition
    /// a named range once. Reject a punch whose combined rolls exceed one take.
    void cue(Start action, const juce::String& auditionClip = {}, std::optional<ProjectLoop> auditionRange = {});
    /// After read-ahead, arm the callback with a sample limit and journal punch boundaries and fades.
    /// Reject offsets that leave no placeable audio before the writer opens any WAVs.
    void beginTake(Start action);
    /// Finish at the audio clock's last position, then place the stems using the submitted journal.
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
    /// Return the armed capture estimate on the message thread, scheduling at most one
    /// volume query on the file worker. A negative estimate means the volume is unknown.
    std::optional<int> armedDiskMinutes();
    /// Synchronize arrangement commands, track input monitoring, and mixer meters on the message thread.
    void refresh();
    void report(juce::String message);
    std::int64_t visibleFrames() const noexcept;

    Processor& processor;
    Recorder& recorder;
    ProjectPlayback& playback;
    const std::function<juce::File()> sessionsDirectory;
    juce::PropertiesFile* const preferences;
    juce::StringArray recentProjects;
    RecordingProject project;
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache thumbnailCache { 96 };
    std::map<juce::String, std::unique_ptr<juce::AudioThumbnail>> thumbnails;
    bool monoMonitor = false, linkTakeEdits = true;
    juce::String expandedTake, touchTrack, ideaTrack;
    ProjectTouch::Control touchControl = ProjectTouch::Control::level;
    std::vector<int> visiblePasses; // Up to four aligned source rows per page, independent of the edit selection.
    std::vector<RecordingProject> history, redoHistory;
    std::vector<ProjectRecovery> recoveries;
    std::unique_ptr<Timeline> timeline;
    std::unique_ptr<Mixer> mixer;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ThreadPool jobs { 1 };
    juce::Viewport viewport;

    juce::TextButton projectMenu { "Project" }, add { "Add track" }, import { "Import audio" };
    juce::TextButton clips { "Clip" }, timelineMenu { "Timeline" }, fit { "Fit" };
    juce::TextButton zoomIn { "+" }, zoomOut { juce::String::fromUTF8("−") }, exportButton { "Export mix" };
    juce::Label title, emptyTitle;
    juce::TextButton newProject { "New project" };
    IconButton open { "Open project...", IconButton::Icon::folder, true };
    juce::String notice;
    std::shared_ptr<ExportJob> exportJob;
    Start starting = Start::none;
    std::optional<PendingTake> pending;
    std::shared_ptr<PreparedRecordingRig> preparedSecondRig;
    juce::MemoryBlock preparedSecondState;
    std::shared_ptr<PreparedRecordingRig> monitorSecondRig;
    juce::MemoryBlock monitorSecondState;
    juce::File monitorSecondFile;
    juce::Time monitorSecondModified;
    int monitorSecondRate = 0;
    unsigned monitorSecondRevision = 0;
    std::shared_ptr<const ToneComparison> reampComparison;
    juce::String comparisonClip, pinnedClip;
    juce::MemoryBlock pinnedState, comparedState;
    bool comparingRigs = false;
    unsigned auditionRevision = 0;
    RecordingWaveform::Preview recordingPreview; // Peak bins copied from the writer on the message thread.
    std::optional<double> lastTempoTap;
    std::vector<ClipCopy> clipClipboard; // Source paths are relative to the currently open project.
    juce::StringArray selectedClipIds;
    std::optional<ProjectLoop> timeSelection;
    std::optional<RecordingProject> mixBefore;
    ProjectInputMonitorMix publishedInputMonitor;
    double mixerSaveDue = 0; // JUCE monotonic milliseconds, or zero when no save is scheduled.
    bool working = false, cueLoading = false;
    unsigned cueRevision = 0;
    int selectedTrack = -1, selectedClip = -1;
    std::vector<int> armedTracks;
    // Message-thread cache. Recalculate channel cost on every arm or format change.
    juce::File capacityFolder;
    juce::int64 capacityBytes = -1;
    double nextCapacityCheck = 0;
    bool readingCapacity = false;
    /// Display scales before a combined zoom-in step. Empty values use Fit or the project lane height.
    struct CombinedZoomStep
    {
        std::optional<double> timeScale;
        std::optional<int> laneOverride;
        bool operator==(const CombinedZoomStep&) const = default;
    };
    std::vector<CombinedZoomStep> combinedZoomHistory;
    std::optional<double> zoomFramesPerPixel;
    std::optional<int> waveformHeightOverride, laneHeightOverride;
    std::int64_t cursor = 0;
};
} // namespace cyfrin::ui
