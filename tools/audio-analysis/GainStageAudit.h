#pragma once

#include <filesystem>
#include <iosfwd>

/// Compare stage levels and probe distortion for the given input file and write the report to the caller's stream.
/// @param protection Enable the engine output ceiling to check delivery levels. Leave off to inspect raw stage peaks.
void writeGainStageAudit(const std::filesystem::path& input, std::ostream& report, bool protection = false);
