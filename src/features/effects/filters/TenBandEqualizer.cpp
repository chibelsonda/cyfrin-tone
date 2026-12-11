#include "features/effects/filters/TenBandEqualizer.h"

namespace cyfrin
{
TenBandEqualizer::TenBandEqualizer() noexcept : GraphicEqBank(bands, q) {}
} // namespace cyfrin
