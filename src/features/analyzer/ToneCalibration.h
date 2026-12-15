#pragma once

#include "core/parameters/Preset.h"
#include "features/analyzer/DryPassage.h"
#include "features/analyzer/ToneReference.h"

#include <functional>

namespace cyfrin
{
inline constexpr std::array toneCalibrationControls { Param::ampBass, Param::ampMiddle, Param::ampTreble, Param::output };

/// Suggested controls and comparison results produced by an offline reference match.
struct ToneCalibration
{
    static constexpr unsigned maxRenders = 14;

    Values values;
    ToneReferenceProfile before, after;
    double beforeSpectralErrorDb, afterSpectralErrorDb;
    unsigned renders;
};

/// Search control changes using the supplied dry source and rig renderer and score them against the reference.
ToneCalibration calibrateRigFromReference(const ToneReferenceProfile& reference, const Wave& dry,
                                           DryPassage passage, const Values& initial, bool adjustAmpTone,
                                           const std::function<Wave(const Wave&, const Values&)>& renderRig,
                                           const std::function<void(unsigned)>& onRender = {});

/// Search control changes for a portable preset with the offline engine.
ToneCalibration calibratePresetFromReference(const ToneReferenceProfile& reference, const Wave& dry,
                                             DryPassage passage, const Preset& preset,
                                             const std::function<void(unsigned)>& onRender = {});
} // namespace cyfrin
