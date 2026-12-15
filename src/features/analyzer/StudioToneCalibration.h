#pragma once

#include "features/analyzer/ToneCalibration.h"
#include "features/analyzer/ToneComparison.h"
#include "features/analyzer/ToneRigRanking.h"

#include <stop_token>

namespace cyfrin
{
struct ReampRig;

/// Render and compare the current rig on a worker to suggest control changes from the supplied reference.
ToneCalibration calibrateStudioRig(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                                    const ReampRig& rig, std::stop_token stop = {},
                                    const std::function<void(unsigned)>& onRender = {});
/// Render level-matched before and after clips at the requested playback rate in Hz.
ToneComparison renderStudioComparison(const Wave& dry, DryPassage passage, const ReampRig& rig,
                                      const Values& calibrated, unsigned playbackRate, std::stop_token stop = {});
/// Evaluate candidate circuit amps and cabinets against the reference while preserving the rest of the rig.
ToneRigRanking rankStudioRigs(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                              const ReampRig& rig, std::stop_token stop = {},
                              const std::function<void(unsigned)>& onRender = {});
/// Prepare before and after audition audio for the selected ranked rig.
ToneComparison renderRankedStudioComparison(const Wave& dry, DryPassage passage, const ReampRig& rig,
                                            const ToneRigCandidate& candidate, unsigned playbackRate,
                                            std::stop_token stop = {});
} // namespace cyfrin
