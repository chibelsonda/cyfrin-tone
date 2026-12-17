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

    /// Encode the bounded journal for the Recorder writer. All timing fields are in project sample frames.
    juce::String serialize() const;
};

/// Identifies an unfinished arrangement placement under the project's takes directory.
struct ProjectRecovery
{
    juce::File folder;
    ProjectRecording recording;
};

/// Build arrangement clips from completed stems. On failure the project remains unchanged.
juce::Result placeProjectRecording(RecordingProject& project, const ProjectRecording& recording, const Recorder::Take& take);

/// Find valid journals with audio that the current manifest has yet to place. Run on a disk worker.
std::vector<ProjectRecovery> findProjectRecoveries(const RecordingProject& project);

/// Restore finalized audio or copy a readable checkpoint, then place it in the project without saving the manifest.
/// The original recording and journal are preserved. Run on a disk worker.
juce::Result recoverProjectRecording(RecordingProject& project, const ProjectRecovery& recovery, juce::String& warning);
} // namespace cyfrin
