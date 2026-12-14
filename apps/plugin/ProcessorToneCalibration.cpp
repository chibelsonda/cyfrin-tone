#include "apps/plugin/Processor.h"

#include "features/analyzer/ToneCalibration.h"
#include "features/recorder/TakeReamp.h"

namespace cyfrin
{
bool Processor::applyToneCalibration(const ReampRig& measured, const Values& suggested)
{
    if (!measured.sameSettingsAs(snapshotReampRig()) || (measured.assetsUnchanged && !measured.assetsUnchanged()))
        return false;

    const auto safe = bounded(suggested);
    for (const auto control : toneCalibrationControls)
        if (control == Param::output || measured.hasPrimaryCircuitAmp())
            if (const auto i = index(control); safe[i] != measured.primary[i])
                setParameterValue(control, safe[i]);
    return true;
}
} // namespace cyfrin
