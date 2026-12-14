#include "features/analyzer/ToneComparison.h"

#include "core/audio/Engine.h"
#include "core/serialization/Wave.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace cyfrin
{
namespace
{
constexpr auto targetLufs = -23.0;
constexpr auto peakCeilingDbfs = -1.0;
constexpr auto toleranceLu = 0.025;
constexpr auto loudnessOffset = -0.691;

using Coefficients = std::array<double, 3>;

class Biquad
{
public:
    Biquad(Coefficients numerator, Coefficients denominator, unsigned rate)
    {
        const auto ratio = (48000.0 - rate) / (48000.0 + rate);
        const auto ratioSquared = ratio * ratio;
        // Apply the bilinear sample-rate transform to the published 48 kHz coefficients.
        const auto transform = [ratio, ratioSquared](const Coefficients& coefficients) -> Coefficients
        {
            const auto [constant, linear, quadratic] = coefficients;
            return { constant + linear * ratio + quadratic * ratioSquared,
                     linear * (1.0 + ratioSquared) + 2.0 * ratio * (constant + quadratic),
                     quadratic + linear * ratio + constant * ratioSquared };
        };
        a = transform(denominator);
        b = transform(numerator);
        for (auto& coefficient : b)
            coefficient /= a[0];
        a[1] /= a[0];
        a[2] /= a[0];
    }

    double process(double input)
    {
        const auto output = b[0] * input + firstState;
        firstState = b[1] * input - a[1] * output + secondState;
        secondState = b[2] * input - a[2] * output;
        return output;
    }

private:
    Coefficients a {}, b {};
    double firstState = 0.0, secondState = 0.0;
};

// ITU-R BS.1770-5 Annex 1, Tables 1 and 2.
struct KWeighting
{
    explicit KWeighting(unsigned rate)
        : shelf({ 1.53512485958697, -2.69169618940638, 1.19839281085285 },
                { 1.0, -1.69065929318241, 0.73248077421585 }, rate),
          highPass({ 1.0, -2.0, 1.0 }, { 1.0, -1.99004745483398, 0.99007225036621 }, rate) {}

    double power(double sample)
    {
        const auto weighted = highPass.process(shelf.process(sample));
        return weighted * weighted;
    }

    Biquad shelf, highPass;
};

double samplePeak(const Wave& audio)
{
    double peak = 0.0;
    for (const auto* channel : { &audio.left, &audio.right })
        for (const auto sample : *channel)
        {
            if (!std::isfinite(sample))
                throw std::runtime_error("A comparison render contains invalid samples");
            peak = std::max(peak, std::abs(static_cast<double>(sample)));
        }
    return peak;
}

class LoudnessMeasurement
{
public:
    LoudnessMeasurement(const Wave& audio, std::size_t phraseFrames)
    {
        if (audio.rate < Engine::minimumSampleRate || audio.rate > Engine::maximumSampleRate
            || phraseFrames == 0 || phraseFrames > audio.left.size()
            || (!audio.right.empty() && audio.right.size() != audio.left.size()))
            throw std::runtime_error("Expected matching WAV clips with a nonempty comparison phrase");

        const auto peak = samplePeak(audio);
        if (peak == 0.0)
            throw std::runtime_error("A comparison render is silent");
        maximumGain = peakCeilingDbfs - 20.0 * std::log10(peak);

        const auto step = static_cast<std::size_t>(std::lround(audio.rate / 10.0));
        std::array<double, 4> recentSteps {};
        const auto blockFrames = step * recentSteps.size();
        const auto steps = std::max(phraseFrames, blockFrames) / step;
        blockPowers.reserve(steps - recentSteps.size() + 1);
        KWeighting left(audio.rate), right(audio.rate);
        for (std::size_t part = 0; part < steps; ++part)
        {
            double energy = 0.0;
            for (std::size_t frame = part * step; frame < (part + 1) * step; ++frame)
            {
                energy += left.power(frame < phraseFrames ? audio.left[frame] : 0.0f);
                if (!audio.right.empty())
                    energy += right.power(frame < phraseFrames ? audio.right[frame] : 0.0f);
            }
            recentSteps[part % recentSteps.size()] = energy;
            if (part + 1 >= recentSteps.size())
                blockPowers.push_back(std::accumulate(recentSteps.begin(), recentSteps.end(), 0.0)
                                      / static_cast<double>(blockFrames));
        }
    }

    double levelAt(double gainDb) const
    {
        // Gain changes the absolute gate, while the relative gate follows the signal.
        const auto gate = std::pow(10.0, (-70.0 - loudnessOffset - gainDb) / 10.0);
        const auto absoluteMean = meanAbove(gate);
        if (absoluteMean == 0.0)
            throw std::runtime_error("A comparison phrase is too quiet for loudness matching");
        const auto gatedMean = meanAbove(std::max(gate, 0.1 * absoluteMean));
        return loudnessOffset + 10.0 * std::log10(gatedMean) + gainDb;
    }

    double gainLimit() const { return maximumGain; }

private:
    double meanAbove(double threshold) const
    {
        std::size_t count = 0;
        double sum = 0.0;
        for (const auto power : blockPowers)
            if (power > threshold)
            {
                sum += power;
                ++count;
            }
        return count == 0 ? 0.0 : sum / static_cast<double>(count);
    }

    std::vector<double> blockPowers;
    double maximumGain = 0.0;
};

void applyGain(Wave& audio, double gainDb)
{
    const auto gain = std::pow(10.0, gainDb / 20.0);
    for (auto* channel : { &audio.left, &audio.right })
        for (auto& sample : *channel)
            sample = static_cast<float>(sample * gain);
}
} // namespace

ToneComparisonLevels matchToneComparisonLevel(Wave& before, Wave& after, std::size_t phraseFrames)
{
    if (before.rate != after.rate || before.left.size() != after.left.size()
        || before.right.size() != after.right.size())
        throw std::runtime_error("Comparison clips must have the same format and length");

    const LoudnessMeasurement a(before, phraseFrames), b(after, phraseFrames);
    auto gainA = a.gainLimit();
    auto gainB = b.gainLimit();
    const auto target = std::min({ targetLufs, a.levelAt(gainA), b.levelAt(gainB) });
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        const auto levelA = a.levelAt(gainA);
        const auto levelB = b.levelAt(gainB);
        if (std::abs(levelA - target) < toleranceLu && std::abs(levelB - target) < toleranceLu)
        {
            applyGain(before, gainA);
            applyGain(after, gainB);
            return { levelA, levelB };
        }
        gainA = std::min(a.gainLimit(), gainA + target - levelA);
        gainB = std::min(b.gainLimit(), gainB + target - levelB);
    }
    throw std::runtime_error("Could not match comparison loudness within the peak ceiling");
}
} // namespace cyfrin
