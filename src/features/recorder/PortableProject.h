#pragma once

#include "features/recorder/RecordingProject.h"

namespace cyfrin
{
/// Export the current arrangement, its referenced audio, and restorable take and rig data to a new folder.
/// @param project An immutable snapshot with project-relative clip and rig references.
/// @param destination A directory name that does not exist, under an existing parent.
/// @param allowExternalRigAssets The user's choice to include NAM and IR files they may share.
/// @param control Optional cancellation and normalized progress callbacks, invoked on the file worker.
/// @return Success after the new project manifest is published, or an error after rolling back the new copy.
juce::Result exportPortableProject(const RecordingProject& project, const juce::File& destination,
                                  bool allowExternalRigAssets, const ExportControl& control = {});
} // namespace cyfrin
