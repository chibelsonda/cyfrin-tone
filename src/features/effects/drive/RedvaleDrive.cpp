#include "features/effects/drive/RedvaleDrive.h"

namespace cyfrin
{
namespace
{
/// Fitted transfer curves and filter corners in Hz for the two overdrive voices.
struct Calibration
{
    Param drive, tone, level;
    float inputGain, driveRangeDb, driveTaper;
    float couplingHz, emphasis, emphasisHz, clipBias, parallelGain;
    float bodyHz, bodyCut, toneHz, toneSweep, toneRangeDb;
    float peakHz, peakBoost, peakEmphasis;
    float outputAt65, levelTaper;
};

constexpr Calibration driveOne {
    Param::redvaleDriveOneGain, Param::redvaleDriveOneTone, Param::redvaleDriveOneLevel,
    20.83f, 19.64f, 1.51f,
    111.0f, 4.34f, 731.0f, -0.237f, 10.0f,
    808.0f, 0.112f, 902.0f, 0.374f, 1.85f,
    340.0f, 0.0f, 0.0f,
    0.0688f, 1.19f
};
constexpr Calibration driveTwo {
    Param::redvaleDriveTwoGain, Param::redvaleDriveTwoTone, Param::redvaleDriveTwoLevel,
    20.93f, 35.81f, 1.57f,
    48.0f, 2.89f, 1227.0f, -0.148f, 0.20f,
    186.0f, 0.085f, 1576.0f, 1.06f, 0.16f,
    279.0f, 1.16f, 0.043f,
    0.0438f, 3.05f
};

/// Select the calibration without changing the circuit type during playback.
constexpr const Calibration& calibration(RedvaleDrive::Voice voice) noexcept
{
    return voice == RedvaleDrive::Voice::one ? driveOne : driveTwo;
}
} // namespace

void RedvaleDrive::prepare(double sampleRate) noexcept
{
    channels = {};
    oversampler.prepare(sampleRate, OversamplingMode::high);
    oversampledRate = sampleRate * oversampler.factor();
    const auto& curve = calibration(voice);
    couplingCorner = lowpassCoefficient(curve.couplingHz, oversampledRate);
    emphasisCorner = lowpassCoefficient(curve.emphasisHz, oversampledRate);
    bodyCorner = lowpassCoefficient(curve.bodyHz, oversampledRate);
    peakCorner = lowpassCoefficient(curve.peakHz, oversampledRate);
    dcCorner = lowpassCoefficient(22.0f, oversampledRate);
    for (auto* control : { &drive, &tone, &level, &hiPeak })
        setSpeed(*control, 12.0f, sampleRate);
    configure(defaults(), true);
}

void RedvaleDrive::configure(const Values& values, bool immediate) noexcept
{
    const auto& curve = calibration(voice);
    const auto drivePosition = 0.01f * param(values, curve.drive);
    const auto tonePosition = 0.02f * param(values, curve.tone) - 1.0f;
    const auto levelPosition = param(values, curve.level) / 65.0f;
    update(drive, curve.inputGain * dbToGain(curve.driveRangeDb * std::pow(drivePosition, curve.driveTaper)), immediate);
    update(tone, lowpassCoefficient(curve.toneHz * std::exp(tonePosition * curve.toneSweep), oversampledRate), immediate);
    update(level, curve.outputAt65 * std::pow(levelPosition, curve.levelTaper) * dbToGain(tonePosition * curve.toneRangeDb),
           immediate);
    update(hiPeak, voice == Voice::two && param(values, Param::redvaleDriveTwoPeak) >= 0.5f ? 1.0f : 0.0f, immediate);
}

Stereo RedvaleDrive::process(Stereo input) noexcept
{
    const auto& curve = calibration(voice);
    const auto gain = drive.next(), cutoff = tone.next(), outputLevel = level.next();
    const auto peak = hiPeak.next();
    const auto emphasis = curve.emphasis + peak * curve.peakEmphasis;
    const auto peakGain = peak * curve.peakBoost;
    const auto offset = saturate(curve.clipBias);
    auto result = oversampler.process(input, [&, this](Stereo samples)
    {
        for (std::size_t i = 0; i < samples.size(); ++i)
        {
            auto& state = channels[i];
            const auto coupled = samples[i] - state.coupling.process(samples[i], couplingCorner);
            const auto focused = coupled + emphasis * (coupled - state.emphasis.process(coupled, emphasisCorner));
            const auto clipped = saturate(gain * focused + curve.clipBias) - offset;
            // The parallel coupled path lets strong notes keep rising after the clipper reaches its ceiling.
            const auto sum = clipped + curve.parallelGain * coupled;
            const auto dark = state.tone.process(sum - curve.bodyCut * state.body.process(sum, bodyCorner), cutoff);
            const auto voiced = dark + peakGain * (dark - state.peak.process(dark, peakCorner));
            samples[i] = voiced - state.dc.process(voiced, dcCorner);
        }
        return samples;
    });
    for (auto& sample : result)
        sample *= outputLevel;
    return result;
}
} // namespace cyfrin
