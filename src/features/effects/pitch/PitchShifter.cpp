#include "features/effects/pitch/PitchShifter.h"

#include <cmath>

namespace cyfrin
{
void PitchShifter::prepare(double sampleRate)
{
    constexpr double maximumAgeStep = 1.06; // An octave plus the 50-cent fine range.
    shifter.prepare(sampleRate, maximumAgeStep, std::min(10000.0f, static_cast<float>(sampleRate * 0.14)));
    setSpeed(mix, 14.0f, sampleRate);
    configure(defaults(), true);
}

void PitchShifter::configure(const Values& values, bool immediate) noexcept
{
    const auto semitones = std::round(param(values, Param::pitchShiftSemitones)) + 0.01 * param(values, Param::pitchShiftFine);
    shifter.configure(std::exp2(semitones / 12.0), immediate);
    update(mix, param(values, Param::pitchShiftMix) * 0.01f, immediate);
}

Stereo PitchShifter::process(Stereo input) noexcept
{
    const auto wet = shifter.process(input);
    const auto amount = mix.next();
    return { std::lerp(input[0], wet[0], amount), std::lerp(input[1], wet[1], amount) };
}
} // namespace cyfrin
