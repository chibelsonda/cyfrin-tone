#include "features/effects/dynamics/QuietSpectrum.h"

namespace cyfrin
{
void QuietSpectrum::prepare(double sampleRate) noexcept
{
    *this = QuietSpectrum {};
    rate = sampleRate;
    constexpr std::array frequencies { 150.0f, 750.0f, 3500.0f };
    for (std::size_t i = 0; i < crossover.size(); ++i)
        crossover[i] = lowpassCoefficient(frequencies[i], rate);
    fastTracking = timeCoefficient(0.55f, rate);
    avgTracking = timeCoefficient(42.0f, rate);
    learning = timeCoefficient(500.0f, rate);
    adaptation = timeCoefficient(12000.0f, rate);
    for (auto* control : { &reduction, &mix, &sensitivity, &tilt, &transients, &minimum, &cohesion })
        setSpeed(*control, 18.0f, rate);
    configure(defaults(), true);
}

void QuietSpectrum::configure(const Values& values, bool immediate) noexcept
{
    update(reduction, param(values, Param::spectralSuppressorReduction), immediate);
    update(mix, 0.01f * param(values, Param::spectralSuppressorMix), immediate);
    update(sensitivity, 0.18f * (param(values, Param::spectralSuppressorSensitivity) - 50.0f), immediate);
    update(tilt, 0.01f * param(values, Param::spectralSuppressorTilt), immediate);
    update(transients, 0.01f * param(values, Param::spectralSuppressorTransient), immediate);
    update(minimum, -param(values, Param::spectralSuppressorMinimum), immediate);
    update(cohesion, 0.006f * param(values, Param::spectralSuppressorArtifact), immediate);
    const auto smoothing = param(values, Param::spectralSuppressorSmoothing);
    opening = timeCoefficient(std::max(0.6f, smoothing * 0.045f), rate);
    closing = timeCoefficient(smoothing, rate);
    learn = param(values, Param::spectralSuppressorLearn) >= 0.5f;
    freeze = param(values, Param::spectralSuppressorFreeze) >= 0.5f;
}

Stereo QuietSpectrum::process(Stereo input) noexcept
{
    std::array<Stereo, bands> signals {};
    // Differences of parallel low passes sum to the original input at equal band gains.
    for (std::size_t ch = 0; ch < input.size(); ++ch)
    {
        float previous = 0.0f;
        for (std::size_t i = 0; i < crossover.size(); ++i)
        {
            const auto low = splits[ch][i].process(input[ch], crossover[i]);
            signals[i][ch] = low - previous;
            previous = low;
        }
        signals.back()[ch] = input[ch] - previous;
    }

    const auto maximum = std::min(reduction.next(), minimum.next());
    const auto spectralTilt = tilt.next();
    const auto protect = transients.next();
    const auto offset = sensitivity.next();
    const auto width = cohesion.next();
    const auto wet = mix.next();
    std::array<float, bands> targets {};
    for (std::size_t i = 0; i < bands; ++i)
    {
        auto& band = analysis[i];
        const auto power = 0.5f * (signals[i][0] * signals[i][0] + signals[i][1] * signals[i][1]);
        const auto fast = band.fast.process(power, fastTracking);
        const auto average = band.average.process(power, avgTracking);
        const auto levelDb = detectorLevelDb(std::sqrt(average));
        const auto transient = std::clamp((fast / std::max(average, 1.0e-12f) - 2.0f) * 0.25f, 0.0f, 1.0f);
        band.noise.process(levelDb, learn, freeze, transient < 0.1f, adaptation, learning);
        const auto biasedFloorDb = band.noise.estimate() + offset;
        const auto fraction = std::clamp(dbToGain(biasedFloorDb - levelDb), 0.0f, 1.0f);
        const auto spectralPosition = (2.0f * static_cast<float>(i) / static_cast<float>(bands - 1)) - 1.0f;
        const auto depth = std::clamp(maximum * (1.0f + 0.45f * spectralTilt * spectralPosition), 0.0f, minimum.current);
        targets[i] = std::min(depth, -detectorLevelDb(std::max(1.0f - fraction * fraction, 0.01f)))
                   * (1.0f - protect * transient);
    }

    lastReduction = 0.0f;
    for (std::size_t i = 0; i < bands; ++i)
    {
        const auto adjacent = 0.5f * (targets[i == 0 ? i : i - 1] + targets[std::min(i + 1, bands - 1)]);
        const auto target = std::lerp(targets[i], adjacent, width);
        auto& current = analysis[i].attenuation;
        const auto gain = std::lerp(1.0f, dbToGain(-current.process(target, target < current.value ? opening : closing)), wet);
        lastReduction = std::max(lastReduction, -detectorLevelDb(gain));
        for (std::size_t ch = 0; ch < input.size(); ++ch)
            input[ch] += (gain - 1.0f) * signals[i][ch];
    }
    return input;
}

float QuietSpectrum::noiseFloorDb() const noexcept
{
    float sum = 0.0f;
    for (const auto& band : analysis)
        sum += dbToGain(2.0f * band.noise.estimate());
    return detectorLevelDb(std::sqrt(sum));
}
} // namespace cyfrin
