#pragma once

#include "features/analyzer/DryPassage.h"
#include "features/analyzer/ToneComparison.h"

namespace cyfrin
{
struct Preset;
}

/// Write level-matched before and after audio to the requested directory and return their measured levels.
cyfrin::ToneComparisonLevels exportToneComparison(const std::filesystem::path& directory, const cyfrin::Wave& dry,
                                                  cyfrin::DryPassage passage, const cyfrin::Preset& before,
                                                  const cyfrin::Preset& after);
