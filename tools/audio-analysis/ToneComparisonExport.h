#pragma once

#include "features/analyzer/DryPassage.h"
#include "features/analyzer/ToneComparison.h"

namespace cyfrin
{
struct Preset;
}

cyfrin::ToneComparisonLevels exportToneComparison(const std::filesystem::path& directory, const cyfrin::Wave& dry,
                                                  cyfrin::DryPassage passage, const cyfrin::Preset& before,
                                                  const cyfrin::Preset& after);
