#pragma once

#include "features/analyzer/ToneCalibration.h"
#include "features/analyzer/ToneComparison.h"
#include "features/analyzer/ToneRigRanking.h"

#include <stop_token>

namespace cyfrin
{
struct ReampRig;

ToneCalibration calibrateStudioRig(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                                    const ReampRig& rig, std::stop_token stop = {},
                                    const std::function<void(unsigned)>& onRender = {});
ToneComparison renderStudioComparison(const Wave& dry, DryPassage passage, const ReampRig& rig,
                                      const Values& calibrated, unsigned playbackRate, std::stop_token stop = {});
ToneRigRanking rankStudioRigs(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                              const ReampRig& rig, std::stop_token stop = {},
                              const std::function<void(unsigned)>& onRender = {});
ToneComparison renderRankedStudioComparison(const Wave& dry, DryPassage passage, const ReampRig& rig,
                                            const ToneRigCandidate& candidate, unsigned playbackRate,
                                            std::stop_token stop = {});
} // namespace cyfrin
