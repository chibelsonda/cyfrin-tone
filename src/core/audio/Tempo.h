#pragma once

namespace cyfrin
{
/// Lower supported host or local tempo in beats per minute.
inline constexpr double minimumTempo = 30.0;
/// Upper supported host or local tempo in beats per minute.
inline constexpr double maximumTempo = 320.0;
/// Fallback tempo in beats per minute when host timing is unavailable.
inline constexpr double defaultTempo = 120.0;
} // namespace cyfrin
