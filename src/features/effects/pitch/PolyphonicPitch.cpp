#include "features/effects/pitch/PolyphonicPitch.h"

#include <cmath>

namespace cyfrin
{
void PolyphonicPitch::prepare(double sampleRate)
{
    shifter.prepare(sampleRate);
    setSpeed(ratio, 12.0f, sampleRate);
    setSpeed(mix, 14.0f, sampleRate);
    configure(defaults(), true);
}

void PolyphonicPitch::configure(const Values& values, bool immediate) noexcept
{
    const auto shift = param(values, Param::polyPitchShift);
    update(ratio, std::exp2(shift / 12.0f), immediate);
    update(mix, shift == 0.0f ? 0.0f : param(values, Param::polyPitchMix) * 0.01f, immediate);
}

Stereo PolyphonicPitch::process(Stereo input, float enabled) noexcept
{
    const auto [dry, wet] = shifter.process(input, ratio.next());
    const auto amount = mix.next() * enabled;
    return { std::lerp(dry[0], wet[0], amount), std::lerp(dry[1], wet[1], amount) };
}
} // namespace cyfrin
