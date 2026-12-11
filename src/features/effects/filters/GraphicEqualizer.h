#pragma once

#include "features/effects/filters/GraphicEqBank.h"

namespace cyfrin
{
class GraphicEqualizer final : public GraphicEqBank<5>
{
public:
    static constexpr std::array bands {
        GraphicEqBand { Param::graphicEqLow, 100.0f }, GraphicEqBand { Param::graphicEqLowMid, 250.0f },
        GraphicEqBand { Param::graphicEqMid, 630.0f }, GraphicEqBand { Param::graphicEqHighMid, 1600.0f },
        GraphicEqBand { Param::graphicEqHigh, 4000.0f }
    };
    static constexpr float q = 1.1f;
    GraphicEqualizer() noexcept;
};
} // namespace cyfrin
