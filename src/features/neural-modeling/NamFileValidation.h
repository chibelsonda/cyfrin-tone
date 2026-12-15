#pragma once

#include <cstddef>
#include <initializer_list>
#include <nlohmann/json_fwd.hpp>
#include <string_view>
#include <vector>

namespace cyfrin::nam_file
{
/// Reject unknown architecture fields before Core interprets the configuration.
void requireOptions(const nlohmann::json& object, std::initializer_list<std::string_view> allowed);

/// Decode the exact number of bounded, finite weights required by a validated architecture.
std::vector<float> readWeights(const nlohmann::json& encoded, std::size_t expectedCount);
} // namespace cyfrin::nam_file
