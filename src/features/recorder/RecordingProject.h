#pragma once

#include "core/audio/Tempo.h"
#include "features/recorder/PerformanceVideo.h"
#include "features/recorder/RecorderInputs.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace cyfrin
{
/// Identifies an arrangement track and the capture source available to it.
enum class ProjectTrackRole { guitar, dry, inputOne, inputTwo, backing, audio, reamped, bass, stereoInputs };

/// Return whether this role records the stereo rig and a linked mono DI.
constexpr bool isProjectRigTrack(ProjectTrackRole role) noexcept
{
    return role == ProjectTrackRole::guitar || role == ProjectTrackRole::bass;
}

/// Return whether this role can be armed for an enabled hardware input.
constexpr bool isProjectInputTrack(ProjectTrackRole role) noexcept
{
    return role <= ProjectTrackRole::inputTwo || isProjectRigTrack(role) || role == ProjectTrackRole::stereoInputs;
}

/// An edit of a project-owned audio file. All positions and lengths use project sample frames.
struct ProjectClip
{
    juce::String id = juce::Uuid().toString();
    juce::String asset;
    juce::String take;
    std::int64_t start = 0, offset = 0, length = 0, fadeIn = 0, fadeOut = 0;
    float gainDb = 0.0f;
    juce::String name;
    bool mute = false;
    int pass = 0; // One-based loop pass number. Zero is a regular clip.
    int takeNumber = 0; // One-based ordinal on the original track. Zero identifies older takes or imported audio.
    int chosenPass = 0; // Local phrase selection across linked passes. Zero follows the session choice.
    bool locked = false;
    /// Review status follows every linked copy of a recorded pass without renaming it.
    enum class Review { unrated, keep, favorite };
    Review review = Review::unrated;
    juce::String reviewLabel() const { return review == Review::favorite ? "Favorite | " : review == Review::keep ? "Keep | " : ""; }
    bool operator==(const ProjectClip&) const = default;
};

/// One project-time point for a relative level in dB, stereo balance and linear post-fader Hall send.
struct ProjectMixPoint
{
    std::int64_t frame = 0;
    float gainDb = 0, balance = 0, send = 0;
    bool operator==(const ProjectMixPoint&) const = default;
};

/// One explicitly armed playback control. The arm state belongs to the editor and is never serialized.
struct ProjectTouch
{
    /// One relative mix envelope per gesture, excluding static faders and rig parameters.
    enum class Control { level, balance, send };
    int lane = -1;
    Control control = Control::level;

    /// Apply a normalized position to one envelope without disturbing the other two.
    void apply(ProjectMixPoint& point, float position, float weight = 1.0f) const noexcept;
};

/// Saved mix controls, copied into each prepared transport independently of the editable project.
struct ProjectAutomation
{
    float trimDb = 0, send = 0;
    bool invert = false, read = true;
    std::vector<ProjectMixPoint> points;
    bool operator==(const ProjectAutomation&) const = default;
    /// Interpolate sample-based ramps and hold endpoint values before and after the envelope.
    ProjectMixPoint at(std::int64_t frame) const noexcept;
    /// Check point order, ranges and the per-lane resource bound.
    bool valid(std::int64_t limit) const noexcept;
    /// Merge one message-thread gesture into the envelope with a 10 ms return to the prior curve.
    /// The sample positions must be strictly increasing. Reject invalid or oversized edits atomically.
    juce::Result writeGesture(ProjectTouch target, std::span<const std::pair<std::int64_t, float>> gesture, int rate);
};

/// An independent arrangement lane with its capture role and stereo mixer settings.
struct ProjectTrack
{
    juce::String id = juce::Uuid().toString();
    juce::String name;
    ProjectTrackRole role = ProjectTrackRole::audio;
    juce::String linkedTrack;
    juce::String rig;
    float gainDb = 0.0f, pan = 0.0f;
    bool mute = false, solo = false;
    std::vector<ProjectClip> clips;
    std::optional<bool> monitorInput; // Older tracks inherit the default for their role.
    bool rigPinned = false; // An explicit editable rig is retained when later takes save their original snapshots.
    int takeCount = 0; // Highest capture ordinal assigned on this track.
    int outputGroup = 0; // Zero routes to Master. One through four route through a stereo group.
    int colour = 0; // Index into the arrangement palette.
    int inputFirst = -1; // -1 inherits the lane's historical input assignment.
    std::optional<bool> captureRigDI; // Guitar and bass lanes may override the project capture mode.

    ProjectAutomation automation;
    bool rigPlayback = false; // One mono source through an independent rig before the stereo mixer.
    juce::String frozenAudio, freezeKey;
    float cueSend = 0.0f; // Linear pre-fader send to enabled outputs 3 and 4, from off to unity.
    bool monitorDuringPlayback = false; // On adds live audio outside capture. Auto follows the punch window.

    /// Return the enabled input slot and channel count for this recordable role.
    RecorderInputRange inputRange() const noexcept
    {
        return { inputFirst >= 0 ? inputFirst : role == ProjectTrackRole::inputTwo ? 1 : 0,
                 role == ProjectTrackRole::stereoInputs ? 2 : 1 };
    }

    /// Enable rig monitoring by default. Raw inputs require an explicit opt-in to avoid feedback.
    bool monitorsInput() const noexcept { return monitorInput.value_or(isProjectRigTrack(role)); }

    /// Return whether to capture the raw input, including the optional linked DI on a rig lane.
    bool capturesDry(bool projectDefault) const noexcept
    {
        return !isProjectRigTrack(role) || captureRigDI.value_or(projectDefault);
    }
};

/// Identifies a named cue in integer project sample frames.
struct ProjectMarker
{
    juce::String id = juce::Uuid().toString();
    juce::String name;
    std::int64_t position = 0;
    std::int64_t end = 0; // A positive endpoint turns this cue into a half-open song region.
    int colour = 0;
};

/// Loop endpoints on the project timeline. The final frame is excluded.
struct ProjectLoop
{
    std::int64_t start = 0, end = 0;
    bool operator==(const ProjectLoop&) const = default;
};

/// Timeline ruler and snap settings stored with the project at its meter and tempo.
struct ProjectTimelineSettings
{
    /// Saved lane-height bounds in logical pixels. The editor caps its display to the visible track area.
    static constexpr int minimumLaneHeight = 62, maximumLaneHeight = 8192;
    static constexpr int trackColourCount = 6;
    /// Ruler units and grid subdivisions. Seconds uses a one-second grid.
    enum class Grid { seconds, bar, quarter, eighth, sixteenth };
    Grid grid = Grid::seconds;
    bool snapGrid = false, snapMarkers = false, snapClips = false;
    int laneHeight = minimumLaneHeight; // Logical pixels before desktop scaling.
    int waveformScale = 1; // Visual amplitude multiplier. Does not affect audio.
    bool musicalClock = false;
};

/// Track fader in dB and pan or balance in -1 to +1, with independent mute and solo state.
struct ProjectTrackMix
{
    float gainDb = 0.0f, pan = 0.0f;
    bool mute = false, solo = false;
    bool operator==(const ProjectTrackMix&) const = default;
};

/// Optional cut filters and sample-peak protection applied after the arrangement master fader.
struct ProjectMasterProtection
{
    static constexpr float minimumCeilingDb = -24.0f;
    static constexpr float maximumCeilingDb = -0.1f;

    bool enabled = false;
    float ceilingDb = -1.0f;
    float lowCutHz = 0.0f; // Off at zero, otherwise 20–400 Hz.
    float highCutHz = 0.0f; // Off at zero, otherwise 2000–20000 Hz.
    bool operator==(const ProjectMasterProtection&) const = default;
};

/// Stereo subgroup fader before the master. Cut filters and peak protection remain on the master bus.
struct ProjectGroupMix
{
    static constexpr int count = 4;
    float gainDb = 0.0f, balance = 0.0f;
    bool mute = false, solo = false;
    bool operator==(const ProjectGroupMix&) const = default;
};

/// A project-sample downbeat. Changes start a new measure even after a partial bar.
struct ProjectTempo
{
    std::int64_t frame = 0;
    double bpm = 120;
    MusicalMeter meter;
    bool operator==(const ProjectTempo&) const = default;
};

/// Mixer snapshot in arrangement track order. Master settings apply to playback and stereo mixdown.
struct ProjectMixSettings
{
    static constexpr int maximumTracks = 32;
    std::array<ProjectTrackMix, maximumTracks> tracks {};
    int trackCount = 0;
    float masterGainDb = 0.0f;
    bool masterMute = false;
    ProjectMasterProtection masterProtection;
    double tempo = 120.0; // Quarter notes per minute for timeline playback.
    MusicalMeter meter;
    std::vector<ProjectTempo> tempoChanges;
    std::array<ProjectGroupMix, ProjectGroupMix::count> groups {};
    std::array<int, maximumTracks> outputGroups {};
    std::array<float, maximumTracks> cueGains {}; // Signed pre-fader levels after trim and polarity.
    std::array<ProjectAutomation, maximumTracks> automation {};
    ProjectTouch touch; // Only set when preparing an explicit interactive playback cue.
};

/// Linear contributions for the mono sample and the two independent stereo samples of one track.
struct ProjectTrackGains
{
    float monoLeft = 0, monoRight = 0, stereoLeft = 0, stereoRight = 0;
    float cue = 0; // Centered mono or native stereo, independent of channel and group faders.
    static constexpr int sourceChannels = 3;
};

/// Layout and coefficients shared by live playback and offline mixdown.
struct ProjectMixGains
{
    std::array<ProjectTrackGains, ProjectMixSettings::maximumTracks> tracks {};
    float master = 1.0f;
    ProjectMasterProtection masterProtection;
};

/// Convert validated dB and pan controls to linear gains, applying mute and the shared solo rule.
ProjectMixGains projectMixGains(const ProjectMixSettings& mix) noexcept;

/// Linear left/right gains for the rig output and enabled raw inputs in device callback order.
struct ProjectInputMonitorMix
{
    enum Source { rig, inputOne, inputTwo, secondRig = 1 + maximumRecorderInputs, sourceCount };
    std::array<std::array<float, 2>, sourceCount> gains { { { 1.0f, 1.0f } } };
    std::array<std::array<float, 2>, sourceCount> cueGains {};
    std::array<bool, sourceCount> alwaysOn {};
    bool mono = false; // Monitor fold-down only. Never stored as a project or export setting.
    ProjectLoop countIn; // Project-clock portion of a count-in overlapping pre-roll.
    ProjectLoop punch; // Empty during ordinary playback and unbounded overdubs.
    bool active = false;
    int rigInput = -1; // Enabled input slot used by Studio, or -1 for the normal rig layout.
    int secondRigInput = -1;
    bool operator==(const ProjectInputMonitorMix&) const = default;
};

/// A punch handle in one unit. Zero disables the roll. Beat length follows the meter denominator.
struct ProjectRoll
{
    int bars = 0, beats = 0, seconds = 0;
    /// Limit the lead or tail to four bars, sixteen beats or sixteen seconds.
    bool valid() const noexcept;
    /// Round the complete interval once to avoid cumulative errors at fractional tempos.
    std::int64_t frames(MusicalMeter meter, double tempo, int rate) const noexcept;
};

struct ReampRig;

/// Stores arrangement edits and references to owned recordings under a single project directory.
struct RecordingProject
{
    static constexpr int defaultTrackLimit = 16;
    static constexpr int maximumTrackLimit = ProjectMixSettings::maximumTracks;
    static constexpr int maximumClips = 2048;
    static constexpr int maximumSources = 256;
    static constexpr int maximumSeconds = 3600;
    static constexpr int maximumLoopPasses = 64;
    static constexpr int maximumCountInBars = 4;
    static constexpr int rigTailSeconds = 4;
    /// Runtime-only decoder bound by the standalone controller. File jobs finish before the processor is destroyed.
    std::function<std::shared_ptr<ReampRig>(const juce::MemoryBlock&)> decodeRig;

    juce::File folder;
    juce::String id = juce::Uuid().toString();
    juce::String name;
    /// UTC milliseconds since the Unix epoch. Both are zero until a new or legacy project is first saved.
    juce::int64 createdAtMs = 0, modifiedAtMs = 0;
    int sampleRate = 48000, trackLimit = defaultTrackLimit;
    double tempo = 120.0; // Quarter notes per minute for the grid and lead-in.
    MusicalMeter meter;
    std::vector<ProjectTempo> tempoChanges; // Sorted sample anchors after the initial downbeat.
    static constexpr int maximumPunchFadeMs = 20;
    int punchFadeMs = 0; // Edge overlap inside future punches. Zero preserves hard cuts.
    int phraseFadeMs = 0; // 0–20 ms of linear overlap on pass changes with contiguous source handles.
    int countInBars = 0;
    ProjectRoll punchPreRoll, punchPostRoll;
    int recordingOffset = 0; // Signed project frames, applied once to new arrangement clips.
    int captureBits = 24;      // PCM at 24 bits or IEEE float at 32 bits.
    bool captureRigDI = true;
    float masterGainDb = 0.0f;
    bool masterMute = false;
    ProjectMasterProtection masterProtection;
    std::vector<ProjectTrack> tracks;
    std::vector<ProjectMarker> markers;
    ProjectLoop loop;
    bool loopEnabled = false;
    ProjectTimelineSettings timeline;
    std::array<ProjectGroupMix, ProjectGroupMix::count> groups {};
    std::map<juce::String, int> activePasses; // Capture session ID to the pass shared by all its linked lanes.
    juce::StringArray discardedTakes; // Intentional removals excluded from interrupted-take recovery.

    /// Collect the current fader, pan, mute and solo values in arrangement track order.
    /// Include envelope data only for transport preparation outside the callback.
    ProjectMixSettings mixSettings(bool includeAutomation = true) const;
    /// Count WAV channels for distinct armed lanes in capture order. The first rig uses
    /// the device output layout and the second renders stereo. Invalid layouts return zero.
    int captureChannels(std::span<const int> armed, int primaryRigChannels) const noexcept;
    /// Build the software monitor mix for the armed input lanes without adjusting the recording taps.
    /// @param armed Track indices with disjoint input ranges. Negative or invalid indices are skipped.
    ProjectInputMonitorMix inputMonitorMix(std::span<const int> armed) const;
    /// Return the end of the arrangement in project sample frames, including muted clips.
    std::int64_t end() const noexcept;
    /// Return the sample at which punch monitoring starts, limited by the beginning of the arrangement.
    /// @pre The project tempo, sample rate, and punch region are valid.
    std::int64_t punchPreRollStart() const noexcept;
    /// End of punch capture including available trim handles, capped at the project limit.
    std::int64_t punchPostRollEnd() const noexcept;
    /// Silence the overlapping sections of previous clips on one lane, retaining their sources.
    /// Apply to a disposable playback or edit snapshot. Reject cuts through existing fades.
    /// @param replacement An unplaced clip whose fades are shortened to the available source
    /// handles and matched by the surviving edges. Omit for a fully silent monitor range.
    juce::Result maskRange(int track, ProjectLoop range, ProjectClip* replacement = nullptr);
    /// Return the spacing between grid points in fractional project samples at the validated project tempo.
    double gridStepFrames(std::int64_t frame = 0) const noexcept;
    /// Resolve the active downbeat, quarter-note BPM and meter at a project sample.
    ProjectTempo timingAt(std::int64_t frame) const noexcept;
    /// Zero-based index of the measure that starts at this tempo anchor.
    std::int64_t barsBefore(std::int64_t anchor) const noexcept;
    /// Integrate a roll through tempo and meter changes without moving audio. Negative direction travels earlier.
    std::int64_t rollBoundary(std::int64_t frame, ProjectRoll roll, int direction) const noexcept;
    /// Snap an edit position to the enabled targets.
    /// @param frame Candidate in integer project sample frames within the project duration limit.
    /// @param tolerance Maximum distance to a marker or clip edge, in project sample frames.
    /// @param movingClip Identity to omit so dragging a clip cannot snap to its own old edges.
    /// @return The nearest enabled snap position, using markers then clip edges to break ties with the grid.
    std::int64_t snapFrame(std::int64_t frame, std::int64_t tolerance, const juce::String& movingClip = {}) const;
    /// Return whether the clip is a regular clip or belongs to its recording's selected loop pass.
    bool isActive(const ProjectClip& clip) const;
    /// Return the ordered pass numbers still represented in the arrangement for a recording session.
    std::vector<int> passesFor(const juce::String& recording) const;
    /// Select a pass that still has clips in the arrangement.
    bool selectPass(const juce::String& recording, int pass);
    /// Promote one complete half-open phrase across every recorded lane on a disposable edit snapshot.
    /// Checks source availability and rejects gaps, overlapping edits and locked clips before publishing.
    juce::Result promotePhrase(juce::String take, int pass, ProjectLoop range);
    /// Toggle one rating across the recorded pass and its linked DI, preserving source audio and comp choices.
    bool reviewPass(const juce::String& take, int pass, ProjectClip::Review rating);
    /// Mute earlier loop passes on one armed lane and its partner in a retry snapshot. Reject partial overlaps.
    juce::Result prepareRetry(int lane);
    /// Reject edits that move, modify or delete a locked clip. Explicit unlocking is allowed.
    bool preservesLocks(const RecordingProject& previous) const;
    /// After removing clips, retain the active pass if present or select the last surviving pass.
    void repairLoopPassSelection(const juce::String& take);
    /// Rename all edits belonging to the same recording, including inactive passes and linked lanes.
    bool renameTake(const juce::String& take, juce::String name);
    /// Copy all linked edits immediately after the take, keeping the underlying source files shared.
    /// @return The new take ID on success, or an empty string when the take or space is unavailable.
    juce::String duplicateTake(juce::String take);
    /// Remove the linked edits and suppress automatic recovery of the removed take's journal.
    bool removeTake(juce::String take);
    /** Remove a lane and its edits from the manifest while retaining the source assets.
        @param trackId Stable ID of the lane to remove.
        @return True on success. The project is unchanged if the lane is missing or recovery history is full.
    */
    bool removeTrack(const juce::String& trackId);
    /// Resolve an existing project audio or rig file after checking its path and real location.
    juce::File resolveAsset(const juce::String& relative) const;
    /// Check project data and resource limits without opening audio files.
    juce::Result validate() const;
    /// Start an independent copy with fresh identity and no inherited save dates. Retains asset references.
    void startNewIdentity();
    /// Validate and publish the manifest, preserving a readable previous revision first.
    /// Only a successful replacement updates the save dates. Performs synchronous file I/O.
    /// @pre The caller owns the snapshot exclusively and the project directory exists.
    juce::Result save();
    /// Load a validated manifest without changing the destination on failure.
    static juce::Result load(const juce::File& file, RecordingProject& destination);
    /// Copy the active edits inside a half-open range onto the same lanes at a new start sample.
    /// Optionally include the relative mix envelopes. Locks, conflicting audio or invalid bounds reject the entire edit.
    juce::Result copyRange(std::span<const int> lanes, ProjectLoop range, std::int64_t destination, bool includeAutomation);
    /// Restore the last edit to disk and exchange snapshots only after successful publication.
    /// The message thread supplies the undo and redo stacks in either direction.
    juce::Result restoreEdit(std::vector<RecordingProject>& from, std::vector<RecordingProject>& to);
    /// Expand an explicit selection to aligned active channels of each take in lane and clip order.
    /// Independent edits that no longer share boundaries remain separate.
    std::vector<std::pair<int, int>> editGroup(std::vector<std::pair<int, int>> selection) const;
    /// Split an existing clip in place, retaining source continuity and its take association.
    bool split(int track, int clip, std::int64_t frame);
    /// Apply complementary linear fades to two active clips with a partial overlap on one track.
    /// @return Whether the overlap can be crossfaded without interfering with the opposite clip ends.
    bool crossfade(int track, int firstClip, int secondClip);
};

/// Decoder-only state for one cue. The transport owns the stop flag until its read-ahead thread joins.
/// Offline readers leave decoding null and reconstruct arbitrary positions without a loop cache.
struct ProjectReadContext
{
    const std::atomic<bool>* decoding = nullptr;
    std::optional<ProjectLoop> loop;
};

/// Bind a project reader to its transport before the worker's first read. Other JUCE readers are unaffected.
void bindProjectPlayback(juce::AudioFormatReader& reader, ProjectReadContext context);

/// Open a stereo live rig reader or validate the pre-fader cache on the file worker. The source stays editable.
/// @param context Optional enclosing project reader state, borrowed through the lifetime of its rig reader.
std::unique_ptr<juce::AudioFormatReader> openProjectRig(const RecordingProject& project, const ProjectTrack& track,
                                                      juce::Result& status, const ProjectReadContext* context = nullptr);
/// Render one live phrase to a new stereo float cache on the file worker. Update the snapshot only on success.
juce::Result freezeProjectRig(RecordingProject& project, int lane, const ExportControl& control = {});

struct ToneComparison;
/// Replace one audible processed clip in a private stereo mix for each matched audition side.
/// @param start Project sample at which both phrases begin. The phrase must fit inside the clip.
/// @param pair On success contains both full mixes at a common safe gain. Run on a file worker.
juce::Result mixProjectComparison(const RecordingProject& project, const juce::String& clipId,
                                  std::int64_t start, ToneComparison& pair);

/// Open the arrangement as a stereo reader on a worker, applying faders, pan, mute and solo.
/// Stateful master protection is applied to the decoded samples by each sequential output path.
/// @param minimumFrames Pad with silence up to this project frame for loop capture.
std::unique_ptr<juce::AudioFormatReader> openProjectMix(const RecordingProject& project, juce::Result& status,
                                                       std::int64_t minimumFrames = 0);

/// Open pre-fader track audio on a worker in groups of mono, stereo left and stereo right channels.
/// @param minimumFrames Pad with silence for a loop that extends past the project audio.
/// @param stopBefore Optional exclusive project frame for a single audition. Retains absolute source positions.
std::unique_ptr<juce::AudioFormatReader> openProjectTracks(const RecordingProject& project, juce::Result& status,
                                                          std::int64_t minimumFrames = 0,
                                                          std::optional<std::int64_t> stopBefore = {});

/// Copy or resample supported mono or stereo audio to a new project asset and return its source region.
juce::Result importProjectAudio(const RecordingProject& project, const juce::File& input, ProjectClip& clip);

/// Flatten the audible mono edits of a DI lane before its fader to an unused float WAV on a worker.
/// Returns the timeline start and duration in placement. The caller owns the temporary file.
/// @param range Optional common delivery window. By default only the edited performance is rendered.
/// @param tailMilliseconds Silence padding after the window, from 0 to 10000 ms.
juce::Result writeCompositeDI(const RecordingProject& project, int lane, const juce::File& output,
                              ProjectClip& placement, const ExportControl& control = {},
                              std::optional<ProjectLoop> range = {}, int tailMilliseconds = 0);

/// Offline delivery settings. The default keeps the original stereo project mix and sample rate.
struct ProjectMixExportOptions
{
    int sampleRate = 0; // Hz, or zero to retain the project rate.
    bool mono = false;
    bool normalize = false; // Peak-normalize to -1 dBFS after master processing and resampling.
    bool dither = false; // TPDF for integer WAV or FLAC.
    bool includeMasterEffects = true;
    int tailMilliseconds = 0; // Decay after the selected range, from 0 to 10000 ms.
    bool returnOnly = false; // Isolate the shared Hall when rendering an aligned stem.
};

/// Select and render aligned project stems. By default they match the audible track balance before the master.
struct ProjectStemExportOptions
{
    bool useTrackMix = true;
    std::vector<int> selectedTracks; // Empty means all audible tracks. Indices refer to the project's track order.
    bool combineGroups = false; // Combine lanes routed to the same group into one aligned stem.
    int tailMilliseconds = 0; // Common return decay and silence padding.
    bool dryOnly = false; // Independent DI delivery includes normally muted lanes.
    juce::String folderName; // Optional exact child name for preflighted batch exports.
};

/// Render WAV, FLAC or MP3 and publish it only after the complete offline export succeeds.
/// @param project Arrangement snapshot taken before launching the worker.
/// @param output Unused WAV, FLAC or MP3 path. MP3 requires the optional encoder used by take export.
/// @param bits 16 or 24 for PCM and FLAC, or 32 for floating-point WAV. Ignored for MP3.
/// @param control Optional worker-thread cancellation and normalized progress callbacks.
/// @param range Half-open project sample range. The full arrangement is used when omitted.
/// @param options Delivery settings applied to this render only.
/// @return An error on invalid input, cancellation, encoding failure, or publication failure.
juce::Result exportProjectMix(const RecordingProject& project, const juce::File& output, int bits,
                             const ExportControl& control = {}, std::optional<ProjectLoop> range = std::nullopt,
                             ProjectMixExportOptions options = {});
/// Render aligned pre-master WAVs with a shared origin and duration.
/// @param project Arrangement snapshot taken before launching the worker.
/// @param folder Existing parent directory for the new stem folder.
/// @param control Optional worker-thread cancellation and aggregate normalized progress callbacks.
/// @param range Half-open project sample range. The full arrangement is used when omitted.
/// @param options Select lanes and choose whether to apply track gain and pan.
/// @return An error if the complete set of stems could not be published.
juce::Result exportProjectStems(const RecordingProject& project, const juce::File& folder,
                               const ExportControl& control = {}, std::optional<ProjectLoop> range = std::nullopt,
                               const ProjectStemExportOptions& options = {});
} // namespace cyfrin
