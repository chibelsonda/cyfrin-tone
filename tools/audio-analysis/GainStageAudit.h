#pragma once

#include <filesystem>
#include <iosfwd>

/// Compare stage levels and probe distortion for the given input file and write the report to the caller's stream.
void writeGainStageAudit(const std::filesystem::path& input, std::ostream& report);
