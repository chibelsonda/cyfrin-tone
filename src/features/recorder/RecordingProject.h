#pragma once

#include "features/recorder/PerformanceVideo.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace cyfrin
{
/// Identifies an arrangement track and the capture source available to it.
enum class ProjectTrackRole { guitar, dry, inputOne, inputTwo, backing, audio, reamped, bass };

/// Return whether this role records the stereo rig and a linked mono DI.
constexpr bool isProjectRigTrack(ProjectTrackRole role) noexcept
{
    return role == ProjectTrackRole::guitar || role == ProjectTrackRole::bass;
}

/// Return whether this role can be armed for an enabled hardware input.
constexpr bool isProjectInputTrack(ProjectTrackRole role) noexcept
{
    return role <= ProjectTrackRole::inputTwo || isProjectRigTrack(role);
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

    /// Enable rig monitoring by default. Raw inputs require an explicit opt-in to avoid feedback.
    bool monitorsInput() const noexcept { return monitorInput.value_or(isProjectRigTrack(role)); }
};

/// Identifies a named cue in integer project sample frames.
struct ProjectMarker
{
    juce::String id = juce::Uuid().toString();
    juce::String name;
    std::int64_t position = 0;
};

/// Loop endpoints on the project timeline. The final frame is excluded.
struct ProjectLoop { std::int64_t start = 0, end = 0; };

/// Timeline ruler and snap settings stored with the project. Musical positions use its fixed 4/4 tempo.
struct ProjectTimelineSettings
{
    /// Ruler units and grid subdivisions. Seconds uses a one-second grid.
    enum class Grid { seconds, bar, quarter, eighth, sixteenth };
    Grid grid = Grid::seconds;
    bool snapGrid = false, snapMarkers = false, snapClips = false;
};

/// Track fader in dB and pan or balance in -1 to +1, with independent mute and solo state.
struct ProjectTrackMix
{
    float gainDb = 0.0f, pan = 0.0f;
    bool mute = false, solo = false;
    bool operator==(const ProjectTrackMix&) const = default;
};

/// Sample-peak protection applied after the arrangement master fader.
struct ProjectMasterProtection
{
    static constexpr float minimumCeilingDb = -24.0f;
    static constexpr float maximumCeilingDb = -0.1f;

    bool enabled = false;
    float ceilingDb = -1.0f;
    bool operator==(const ProjectMasterProtection&) const = default;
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
};

/// Linear contributions for the mono sample and the two independent stereo samples of one track.
struct ProjectTrackGains
{
    float monoLeft = 0, monoRight = 0, stereoLeft = 0, stereoRight = 0;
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

/// Linear left/right gains for the rig output and the first two enabled raw inputs.
struct ProjectInputMonitorMix
{
    enum Source { rig, inputOne, inputTwo, sourceCount };
    std::array<std::array<float, 2>, sourceCount> gains { { { 1.0f, 1.0f }, {}, {} } };
    bool active = false;
    bool monoRig = false;
    bool operator==(const ProjectInputMonitorMix&) const = default;
};

/// Stores arrangement edits and references to owned recordings under a single project directory.
struct RecordingProject
{
    static constexpr int defaultTrackLimit = 16;
    static constexpr int maximumTrackLimit = ProjectMixSettings::maximumTracks;
    static constexpr int maximumClips = 2048;
    static constexpr int maximumSeconds = 3600;
    static constexpr int maximumLoopPasses = 64;
    static constexpr int maximumPunchPreRollBars = 4;

    juce::File folder;
    juce::String id = juce::Uuid().toString();
    juce::String name;
    int sampleRate = 48000, trackLimit = defaultTrackLimit;
    double tempo = 120.0; // Quarter notes per minute for the 4/4 lead-in.
    int countInBars = 0;
    int punchPreRollBars = 0; // Arrangement bars in 4/4 before the punch start.
    int recordingOffset = 0; // Signed project frames, applied once to new arrangement clips.
    float masterGainDb = 0.0f;
    bool masterMute = false;
    ProjectMasterProtection masterProtection;
    std::vector<ProjectTrack> tracks;
    std::vector<ProjectMarker> markers;
    ProjectLoop loop;
    bool loopEnabled = false;
    ProjectTimelineSettings timeline;
    std::map<juce::String, int> activePasses; // Capture session ID to the pass shared by all its linked lanes.

    /// Collect the current fader, pan, mute and solo values in arrangement track order.
    ProjectMixSettings mixSettings() const noexcept;
    /// Build the software monitor mix for the armed input lanes without adjusting the recording taps.
    /// @param first Track index for enabled input 1 or the rig, or -1 when disarmed.
    /// @param second Track index for enabled input 2, or -1 when disarmed.
    ProjectInputMonitorMix inputMonitorMix(int first, int second) const noexcept;
    /// Return the end of the arrangement in project sample frames, including muted clips.
    std::int64_t end() const noexcept;
    /// Return the sample at which punch monitoring starts, limited by the beginning of the arrangement.
    /// @pre The project tempo, sample rate, and punch region are valid.
    std::int64_t punchPreRollStart() const noexcept;
    /// Return the spacing between grid points in fractional project samples at the validated project tempo.
    double gridStepFrames() const noexcept;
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
    /// Resolve an existing project audio or rig file after checking its path and real location.
    juce::File resolveAsset(const juce::String& relative) const;
    /// Check project data and resource limits without opening audio files.
    juce::Result validate() const;
    /// Atomically publish the manifest after validation. The project directory must exist.
    juce::Result save() const;
    /// Load a validated manifest without changing the destination on failure.
    static juce::Result load(const juce::File& file, RecordingProject& destination);
    /// Split an existing clip in place, retaining source continuity and its take association.
    bool split(int track, int clip, std::int64_t frame);
};

/// Open the arrangement as a stereo reader on a worker, applying faders, pan, mute and solo.
/// Stateful master protection is applied to the decoded samples by each sequential output path.
/// @param minimumFrames Pad with silence up to this project frame for loop capture.
std::unique_ptr<juce::AudioFormatReader> openProjectMix(const RecordingProject& project, juce::Result& status,
                                                       std::int64_t minimumFrames = 0);

/// Open pre-fader track audio on a worker in groups of mono, stereo left and stereo right channels.
/// @param minimumFrames Pad with silence for a loop that extends past the project audio.
std::unique_ptr<juce::AudioFormatReader> openProjectTracks(const RecordingProject& project, juce::Result& status,
                                                          std::int64_t minimumFrames = 0);

/// Copy or resample supported mono or stereo audio to a new project asset and return its source region.
juce::Result importProjectAudio(const RecordingProject& project, const juce::File& input, ProjectClip& clip);

/// Render a stereo WAV or FLAC with the saved master protection and publish it when complete.
/// @param project Arrangement snapshot taken before launching the worker.
/// @param output Unused WAV or FLAC path.
/// @param bits 16 or 24 for PCM and FLAC, or 32 for floating-point WAV.
/// @param control Optional worker-thread cancellation and normalized progress callbacks.
/// @param range Half-open project sample range. The full arrangement is used when omitted.
/// @return An error on invalid input, cancellation, encoding failure, or publication failure.
juce::Result exportProjectMix(const RecordingProject& project, const juce::File& output, int bits,
                             const ExportControl& control = {}, std::optional<ProjectLoop> range = std::nullopt);
/// Render audible tracks as post-track, pre-master WAVs with a shared origin and duration.
/// @param project Arrangement snapshot taken before launching the worker.
/// @param folder Existing parent directory for the new stem folder.
/// @param control Optional worker-thread cancellation and aggregate normalized progress callbacks.
/// @param range Half-open project sample range. The full arrangement is used when omitted.
/// @return An error if the complete set of stems could not be published.
juce::Result exportProjectStems(const RecordingProject& project, const juce::File& folder,
                               const ExportControl& control = {}, std::optional<ProjectLoop> range = std::nullopt);
} // namespace cyfrin
