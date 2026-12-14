#include "features/analyzer/ToneReverbAnalysis.h"

#include "core/serialization/Wave.h"
#include "features/analyzer/ToneReference.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>

namespace cyfrin
{
namespace
{
constexpr unsigned blocksPerSecond = 100;
constexpr unsigned quietBlocks = 12;
constexpr unsigned releaseGuardBlocks = 5;
constexpr unsigned peakSearchBlocks = 22;
constexpr unsigned minimumFitBlocks = 11;

std::vector<double> passagePower(const Wave& audio, const ToneReferenceProfile& passage)
{
    if (audio.rate < 22050 || audio.rate > 192000 || passage.sampleRate != audio.rate
        || (!audio.right.empty() && audio.right.size() != audio.left.size())
        || passage.firstFrame > audio.left.size() || passage.frameCount > audio.left.size() - passage.firstFrame
        || passage.frameCount > ToneReferenceProfile::maxDurationSeconds * static_cast<std::size_t>(audio.rate))
        throw std::runtime_error("Invalid reverb analysis passage");

    const auto count = passage.frameCount * blocksPerSecond / audio.rate;
    std::vector<double> powers;
    powers.reserve(count);
    auto first = passage.firstFrame;
    for (std::size_t block = 1; block <= count; ++block)
    {
        const auto last = passage.firstFrame + block * audio.rate / blocksPerSecond;
        double squares = 0.0;
        for (auto frame = first; frame < last; ++frame)
        {
            const auto left = static_cast<double>(audio.left[frame]);
            const auto right = audio.right.empty() ? left : static_cast<double>(audio.right[frame]);
            squares += 0.5 * (left * left + right * right);
        }
        if (!std::isfinite(squares))
            throw std::runtime_error("Reverb analysis requires finite samples");
        powers.push_back(squares / static_cast<double>(last - first));
        first = last;
    }
    return powers;
}

std::optional<std::size_t> dryRelease(std::span<const double> powers)
{
    if (powers.size() < 2 * quietBlocks)
        return std::nullopt;

    const auto peak = std::ranges::max(powers);
    const auto floor = std::ranges::max(powers.last(quietBlocks));
    if (peak < 1.0e-10 || floor > peak * 1.0e-4)
        return std::nullopt;

    const auto threshold = std::max({ 1.0e-10, peak * 1.0e-5, std::min(peak * 1.0e-4, floor * 8.0) });
    for (auto end = powers.size(); end > 0; --end)
        if (powers[end - 1] >= threshold)
            return powers.size() - end >= quietBlocks ? std::optional(end) : std::nullopt;
    return std::nullopt;
}

std::optional<double> fitDecay(std::span<const double> power, double peak, double floor)
{
    constexpr auto high = 0.316227766; // -5 dB
    constexpr auto low = 0.00316227766; // -25 dB
    const auto first = std::ranges::find_if(power, [peak](double value) { return value <= high * peak; });
    const auto last = std::find_if(first, power.end(), [peak](double value) { return value <= low * peak; });
    if (last == power.end() || last - first + 1 < minimumFitBlocks
        || std::any_of(last, power.end(), [peak](double value) { return value > 0.01 * peak; }))
        return std::nullopt;

    const auto count = static_cast<double>(last - first + 1);
    const auto centre = (count - 1.0) / 2.0;
    double timeSquared = 0, timeLevel = 0, sum = 0, levelSquared = 0;
    for (auto value = first; value <= last; ++value)
    {
        if (*value < 4.0 * floor || *value <= 0.0)
            return std::nullopt;
        const auto time = (static_cast<double>(value - first) - centre) / blocksPerSecond;
        const auto level = 10.0 * std::log10((*value - floor) / peak);
        timeSquared += time * time;
        timeLevel += time * level;
        sum += level;
        levelSquared += level * level;
    }

    const auto variance = levelSquared - sum * sum / count;
    if (variance <= 0.0 || timeLevel >= 0.0 || timeLevel * timeLevel < 0.90 * timeSquared * variance)
        return std::nullopt;
    const auto seconds = -60.0 * timeSquared / timeLevel;
    if (seconds < 0.25 || seconds > 15.0)
        return std::nullopt;
    return seconds;
}
} // namespace

std::optional<double> estimateReverbDecaySeconds(const Wave& dry, const ToneReferenceProfile& dryPassage,
                                                 const Wave& reference, const ToneReferenceProfile& referencePassage)
{
    const auto release = dryRelease(passagePower(dry, dryPassage));
    if (!release)
        return std::nullopt;

    const auto powers = passagePower(reference, referencePassage);
    const auto start = *release + releaseGuardBlocks;
    if (powers.size() < start + minimumFitBlocks + quietBlocks)
        return std::nullopt;

    const auto tail = std::span(powers).subspan(start);
    std::vector<double> smoothed;
    smoothed.reserve(tail.size() - 2);
    for (std::size_t i = 2; i < tail.size(); ++i)
        smoothed.push_back((tail[i - 2] + tail[i - 1] + tail[i]) / 3.0);

    const auto early = std::span(smoothed).first(std::min<std::size_t>(peakSearchBlocks, smoothed.size()));
    const auto peak = std::ranges::max_element(early);
    const auto floor = std::ranges::max(std::span(smoothed).last(quietBlocks));
    if (*peak < 1.0e-10 || floor > *peak * 0.000316227766) // Require 35 dB over the floor.
        return std::nullopt;

    return fitDecay(std::span(smoothed).subspan(static_cast<std::size_t>(peak - early.begin())), *peak, floor);
}
} // namespace cyfrin
