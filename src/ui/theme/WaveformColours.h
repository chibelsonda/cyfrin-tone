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

inline Colour waveformColour(int id)
{
    return id > 0 && id <= static_cast<int>(waveformColours.size())
        ? waveformColours[static_cast<std::size_t>(id - 1)].colour : accent;
}
} // namespace cyfrin::ui
