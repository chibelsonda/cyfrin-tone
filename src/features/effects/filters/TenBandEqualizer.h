#pragma once

#include "features/effects/filters/GraphicEqBank.h"

namespace cyfrin
{
/// Ten octave-spaced graphic EQ bands with gain in dB at fixed center frequencies in Hz.
class TenBandEqualizer final : public GraphicEqBank<10>
{
public:
    static constexpr std::array bands {
        GraphicEqBand { Param::tenBandEq31, 31.25f }, GraphicEqBand { Param::tenBandEq62, 62.5f },
        GraphicEqBand { Param::tenBandEq125, 125.0f }, GraphicEqBand { Param::tenBandEq250, 250.0f },
        GraphicEqBand { Param::tenBandEq500, 500.0f }, GraphicEqBand { Param::tenBandEq1k, 1000.0f },
        GraphicEqBand { Param::tenBandEq2k, 2000.0f }, GraphicEqBand { Param::tenBandEq4k, 4000.0f },
        GraphicEqBand { Param::tenBandEq8k, 8000.0f }, GraphicEqBand { Param::tenBandEq16k, 16000.0f }
    };
    static constexpr float q = 1.41421356f;

    /// Bind the octave-spaced band definitions to the shared EQ cascade.
    TenBandEqualizer() noexcept;
};
} // namespace cyfrin
