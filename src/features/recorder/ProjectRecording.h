#pragma once

#include "features/recorder/Recorder.h"
#include "features/recorder/RecordingProject.h"

namespace cyfrin
{
/// Stable placement data saved before the Recorder begins writing project audio.
struct ProjectRecording
{
    juce::String id = juce::Uuid().toString();
    juce::String projectId, primaryTrack, secondaryTrack;
    std::int64_t start = 0, loopFrames = 0;
    int sampleRate = 0, offset = 0, wetLatency = 0; // Legacy wet advances are zero for input-aligned WAVs.
    bool dual = false;
    std::vector<juce::String> additionalTracks; // Stable track IDs in numbered input-stem order.
    bool saveDry = true; // A rig take can deliberately omit its DI while retaining the processed stem.
    int secondRigStem = -1, secondRigLatency = 0; // Additional input index and legacy wet advance in samples.
    std::optional<bool> saveSecondDry; // Earlier journals use the same DI mode for both rigs.

    ProjectLoop punch; // Audible replacement interval. The WAV may contain additional roll on either side.

    int punchFadeMs = 0; // Snapshot at arm time for recovery independent of later project edits.

    unsigned routeStems = 0; // Armed ports at take start, independent of later Studio edits.

    /** Compute the callback stop boundary in source frames for a new, input-aligned take.
        @param project Validated session supplying the punch rolls and timeline length.
        @param passes Number of loop passes that fit in the remaining project clip slots.
        @return Zero if no source frames can be placed. Never pass zero to Recorder as a limit.
    */
    int captureFrameLimit(const RecordingProject& project, std::int64_t passes) const noexcept;

    /// Encode the bounded journal for the Recorder writer. Positions and latency use project sample frames.
    juce::String serialize() const;
};

/// Identifies an unfinished arrangement placement under the project's takes directory.
struct ProjectRecovery
{
    juce::File folder;
    ProjectRecording recording;
};

/// Place every accepted dry frame in range, limiting each wet replacement to rendered audio.
/// A padded tail cannot mask existing clips. On failure the project remains unchanged.
juce::Result placeProjectRecording(RecordingProject& project, const ProjectRecording& recording, const Recorder::Take& take);

/// Find unplaced journals with a readable, requested stream at the project rate. Run on a disk worker.
std::vector<ProjectRecovery> findProjectRecoveries(const RecordingProject& project);

/// Restore only journaled stems at the project rate, then place the common verified range without saving the manifest.
/// The original recording and journal are preserved. Run on a disk worker.
/// @param warning Lists missing streams, unrendered rig tails and original-only ranges in zero-based take frames.
juce::Result recoverProjectRecording(RecordingProject& project, const ProjectRecovery& recovery, juce::String& warning);
/// Recover into an independent sibling project and reopen its published manifest on the file worker.
/// The original manifest, source WAVs and journal remain available even if publication fails.
juce::Result recoverProjectCopy(RecordingProject& project, const ProjectRecovery& recovery, juce::String& warning);
} // namespace cyfrin
