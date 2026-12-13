#include "features/effects/filters/ToneStackEqualizer.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr float bassCentre = 155.0f, middleCentre = 750.0f, trebleCentre = 2700.0f;
constexpr float middleQuality = 0.67f;

ResonantResponse shelfResponse(double centre, double amplitude, bool low) noexcept
{
    const auto shift = std::sqrt(amplitude);
    const auto gain = amplitude * amplitude;
    // Swapping boost and cut exchanges the pole and zero frequencies.
    if (low)
        return { centre / shift, std::numbers::sqrt2, { gain, amplitude, 1.0 } };
    return { centre * shift, std::numbers::sqrt2, { 1.0, amplitude, gain } };
}
} // namespace

double ToneStackEqualizer::Response::magnitudeDb(double rate, double frequency) const noexcept
{
    const auto warped = prewarpFrequency(rate, frequency);
    return 20.0 * std::log10(std::abs(bass.transfer(warped) * middle.transfer(warped) * treble.transfer(warped)));
}

ToneStackEqualizer::Response ToneStackEqualizer::response(double rate, Controls controls) noexcept
{
    return { shelfResponse(prewarpFrequency(rate, bassCentre), dbToGain(controls.bass * 0.5f), true),
             shelfResponse(prewarpFrequency(rate, trebleCentre), dbToGain(controls.treble * 0.5f), false),
             PeakingStage::response(rate, middleCentre, middleQuality, controls.middle) };
}

void ToneStackEqualizer::prepare(double rate) noexcept
{
    bass.centre = prewarpFrequency(rate, bassCentre);
    treble.centre = prewarpFrequency(rate, trebleCentre);
    for (auto* shelf : { &bass, &treble })
    {
        shelf->stage.reset();
        setSpeed(shelf->amplitude, 14.0f, rate);
        shelf->amplitude.setImmediate(1.0f);
    }
    middle.prepare(rate, middleCentre, middleQuality);
}

void ToneStackEqualizer::configure(const Values& values, bool immediate) noexcept
{
    update(bass.amplitude, dbToGain(param(values, Param::toneStackBass) * 0.5f), immediate);
    middle.configure(param(values, Param::toneStackMiddle), immediate);
    update(treble.amplitude, dbToGain(param(values, Param::toneStackTreble) * 0.5f), immediate);
}

Stereo ToneStackEqualizer::process(Stereo input) noexcept
{
    const auto low = shelfResponse(bass.centre, bass.amplitude.next(), true);
    const auto high = shelfResponse(treble.centre, treble.amplitude.next(), false);
    input = bass.stage.process(input, low.warpedFrequency, low.damping, low.taps);
    input = middle.process(input);
    return treble.stage.process(input, high.warpedFrequency, high.damping, high.taps);
}
} // namespace cyfrin
