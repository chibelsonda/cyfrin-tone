#include "features/effects/dynamics/VolumePedal.h"

namespace cyfrin
{
void VolumePedal::prepare(double sampleRate) noexcept
{
    setSpeed(gain, 6.0f, sampleRate);
    gain.setImmediate(1.0f);
}

void VolumePedal::configure(const Values& values, bool immediate) noexcept
{
    const auto position = param(values, Param::volumePosition) * 0.01f;
    // A cubic taper puts halfway travel near -18 dB while preserving mute and unity at the endpoints.
    update(gain, position * position * position, immediate);
}

Stereo VolumePedal::process(Stereo input) noexcept
{
    const auto previous = gain.current;
    // Finish the sweep when the next step is too small to change the float.
    if (previous != gain.target && gain.next() == previous)
        gain.setImmediate(gain.target);
    return { input[0] * gain.current, input[1] * gain.current };
}
} // namespace cyfrin
