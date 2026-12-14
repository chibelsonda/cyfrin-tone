#pragma once

#include <filesystem>
#include <iosfwd>

void writeGainStageAudit(const std::filesystem::path& input, std::ostream& report);
