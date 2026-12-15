#pragma once

#include "features/analyzer/ToneDelayAnalysis.h"

#include <optional>

namespace cyfrin
{
struct Preset;
struct ToneCalibration;
struct ToneReferenceProfile;
}

struct ReferenceEffectEstimates
{
    cyfrin::ToneDelayEstimate delay;
    std::optional<double> reverbDecaySeconds;
};

/// Print the reference ranges and measured before and after changes for the calibration result.
void printToneCalibrationReport(const cyfrin::Preset& base, const cyfrin::Preset& calibrated,
                                const cyfrin::ToneReferenceProfile& reference, const cyfrin::ToneReferenceProfile& dry,
                                const cyfrin::ToneCalibration& calibration, const ReferenceEffectEstimates& effects);
