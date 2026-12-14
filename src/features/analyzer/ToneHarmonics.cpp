#include "features/analyzer/ToneHarmonics.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cyfrin
{
namespace
{
constexpr auto minimumPitch = 40.0;
constexpr auto maximumPitch = 1200.0;
constexpr auto minimumHarmonicShare = 0.85;
constexpr unsigned lastHarmonic = 8;
constexpr unsigned minimumWindows = 3;

double ratioDb(double ratio)
{
    return 10.0 * std::log10(std::max(1.0e-5, ratio));
}

double peakPosition(std::span<const double> power, std::size_t peak)
{
    const auto left = std::log(std::max(1.0e-30, power[peak - 1]));
    const auto middle = std::log(std::max(1.0e-30, power[peak]));
    const auto right = std::log(std::max(1.0e-30, power[peak + 1]));
    const auto curvature = left - 2.0 * middle + right;
    const auto shift = curvature < 0.0 ? std::clamp(0.5 * (left - right) / curvature, -0.5, 0.5) : 0.0;
    return static_cast<double>(peak) + shift;
}

double partialPower(std::span<const double> power, double centre, double halfWidth)
{
    const auto first = static_cast<std::size_t>(std::max(1.0, std::ceil(centre - halfWidth)));
    const auto end = std::min(power.size(), static_cast<std::size_t>(std::floor(centre + halfWidth)) + 1);
    if (end <= first)
        return 0;
    const auto partial = power.subspan(first, end - first);
    return std::accumulate(partial.begin(), partial.end(), 0.0);
}

bool sufficientWindows(const ToneHarmonics& profile)
{
    return profile.pitchedWindows() >= minimumWindows && profile.pitchedWindows() * 5 >= profile.analyzedWindows();
}
} // namespace

void ToneHarmonics::observe(std::span<const double> power, double binWidth)
{
    if (power.size() < 3 || !(binWidth >= 1.0 && binWidth <= minimumPitch / 2))
        return;
    const auto lowestAudibleBin = static_cast<std::size_t>(std::ceil(20.0 / binWidth));
    if (lowestAudibleBin >= power.size())
        return;
    ++analyzed;
    const auto first = static_cast<std::size_t>(std::lround(minimumPitch / binWidth));
    const auto last = std::min(power.size() - 2, static_cast<std::size_t>(std::lround(maximumPitch / binWidth)));
    const auto audioBand = power.subspan(lowestAudibleBin);
    const auto total = std::accumulate(audioBand.begin(), audioBand.end(), 0.0);
    if (total <= 0.0)
        return;
    const auto strongest = std::ranges::max(audioBand);

    // Require an observed fundamental and a dominant series before measuring overtones.
    for (auto peak = first; peak <= last; ++peak)
    {
        if (power[peak] < 0.02 * strongest || power[peak] <= power[peak - 1] || power[peak] <= power[peak + 1])
            continue;
        const auto fundamental = peakPosition(power, peak);
        const auto hertz = fundamental * binWidth;
        if (hertz < minimumPitch || hertz > maximumPitch)
            continue;
        const auto halfWidth = std::min(2.5, 0.45 * fundamental);
        const auto base = partialPower(power, fundamental, halfWidth);
        if (base < 0.03 * total)
            continue;
        double even = 0, odd = 0;
        for (unsigned order = 2; order <= lastHarmonic; ++order)
        {
            auto& overtones = order % 2 == 0 ? even : odd;
            overtones += partialPower(power, order * fundamental, halfWidth);
        }
        if (base + even + odd < minimumHarmonicShare * total)
            continue;

        const auto midi = static_cast<int>(std::lround(69.0 + 12.0 * std::log2(hertz / 440.0)));
        auto note = std::ranges::find(notes, midi, &Note::midi);
        if (note == notes.end())
            note = notes.insert(note, Note { midi });
        ++note->windows;
        ++pitched;
        note->even += even / base;
        note->odd += odd / base;
        return;
    }
}

std::optional<OvertoneLevels> ToneHarmonics::levels() const
{
    if (!sufficientWindows(*this))
        return std::nullopt;
    double even = 0, odd = 0;
    for (const auto& note : notes)
    {
        even += note.even;
        odd += note.odd;
    }
    return OvertoneLevels { ratioDb(even / pitched), ratioDb(odd / pitched) };
}

std::optional<HarmonicComparison> HarmonicComparison::between(const ToneHarmonics& reference, const ToneHarmonics& other)
{
    if (!sufficientWindows(reference) || !sufficientWindows(other))
        return std::nullopt;
    unsigned matched = 0;
    double even = 0, odd = 0, squaredError = 0;
    for (const auto& note : reference.notes)
    {
        const auto pair = std::ranges::find(other.notes, note.midi, &ToneHarmonics::Note::midi);
        if (pair == other.notes.end())
            continue;
        const auto count = std::min(note.windows, pair->windows);
        const auto evenDifference = ratioDb(pair->even / pair->windows) - ratioDb(note.even / note.windows);
        const auto oddDifference = ratioDb(pair->odd / pair->windows) - ratioDb(note.odd / note.windows);
        matched += count;
        even += count * evenDifference;
        odd += count * oddDifference;
        squaredError += count * (evenDifference * evenDifference + oddDifference * oddDifference);
    }
    if (matched < minimumWindows || matched * 2 < std::max(reference.pitched, other.pitched))
        return std::nullopt;
    return HarmonicComparison { std::sqrt(squaredError / (2.0 * matched)), { even / matched, odd / matched }, matched };
}
} // namespace cyfrin
