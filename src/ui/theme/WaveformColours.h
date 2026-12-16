#pragma once

#include "ui/theme/StudioTheme.h"

#include <array>

namespace cyfrin::ui
{
/// Named waveform color option shared by Recorder and Practice.
struct WaveformColour
{
    const char* name;
    Colour colour;
};

inline const std::array waveformColours {
    WaveformColour { "Gold", accent },
    WaveformColour { "Mint", Colour(0xff7cd6ba) },
    WaveformColour { "Blue", Colour(0xff84baff) },
    WaveformColour { "Violet", Colour(0xffc3a7f3) },
    WaveformColour { "Coral", Colour(0xfff79491) }
};

/// The first palette entry is Gold. Palette IDs are stored as 1-based preferences.
inline constexpr int defaultWaveformColourId = 1;

/// Return whether an ID names an entry in the shared waveform palette.
inline bool isWaveformColourId(int id) noexcept
{
    return id >= defaultWaveformColourId && id <= static_cast<int>(waveformColours.size());
}

/// Resolve an ID to a waveform color, using Gold for missing or invalid IDs.
inline Colour waveformColour(int id)
{
    return waveformColours[static_cast<std::size_t>((isWaveformColourId(id) ? id : defaultWaveformColourId) - 1)].colour;
}
} // namespace cyfrin::ui
