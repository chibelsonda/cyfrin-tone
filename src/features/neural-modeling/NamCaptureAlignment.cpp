#include "features/neural-modeling/NamCaptureAlignment.h"

#include "features/neural-modeling/NamCaptureCheck.h"

#include <signalsmith-linear/fft.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <vector>

namespace cyfrin
{
namespace
{
constexpr std::size_t repeatFrames = 9 * namV3SampleRate;
constexpr std::size_t windowFrames = namV3SampleRate / 4;
constexpr std::size_t maxShift = namV3SampleRate / 8;

/// Measure energy while retaining the DC term for normalized correlation.
struct Energy
{
    double sum = 0.0, squares = 0.0;

    /// Add or remove a sample from a moving window.
    void add(double value, double weight = 1.0) noexcept
    {
        sum += weight * value;
        squares += weight * value * value;
    }

    double centred() const noexcept { return std::max(0.0, squares - sum * sum / windowFrames); }
};

/// Pick a strong passage away from both ends of the nine-second validation section.
std::pair<std::size_t, double> validationWindow(std::span<const float> first)
{
    std::pair<std::size_t, double> best {};
    for (auto start = std::size_t {namV3SampleRate}; start + 2 * windowFrames < first.size(); start += windowFrames)
    {
        Energy energy;
        for (const auto value : first.subspan(start, windowFrames))
            energy.add(value);
        if (const auto centred = energy.centred(); centred > best.second)
            best = { start, centred };
    }
    return best;
}

/// Find a unique normalized correlation peak within the search radius, independent of return gain and DC offset.
std::optional<int> matchWindow(std::span<const float> head, std::span<const float> tail)
{
    using Complex = std::complex<double>;
    const auto fftSize = std::bit_ceil(head.size() + tail.size() - 1);
    signalsmith::linear::FFT<double> fft(fftSize);
    std::vector<Complex> input(fftSize), reference(fftSize), scan(fftSize);
    Energy source, candidate;
    for (std::size_t i = 0; i < head.size(); ++i)
    {
        input[i] = head[i];
        source.add(head[i]);
        candidate.add(tail[i]);
    }
    fft.fft(input.data(), reference.data());
    std::ranges::fill(input, Complex {});
    std::copy(tail.begin(), tail.end(), input.begin());
    fft.fft(input.data(), scan.data());
    for (std::size_t i = 0; i < fftSize; ++i)
        scan[i] *= std::conj(reference[i]);
    fft.ifft(scan.data(), input.data());

    constexpr double minEnergy = 1.0e-8 * windowFrames; // −80 dBFS RMS in the compared windows.
    const auto sourceEnergy = source.centred();
    if (sourceEnergy < minEnergy)
        return std::nullopt;
    std::vector<double> correlation(2 * maxShift + 1);
    for (std::size_t i = 0; i < correlation.size(); ++i)
    {
        if (const auto candidateEnergy = candidate.centred(); candidateEnergy >= minEnergy)
        {
            const auto dot = input[i].real() / static_cast<double>(fftSize) - source.sum * candidate.sum / windowFrames;
            correlation[i] = dot / std::sqrt(sourceEnergy * candidateEnergy);
        }
        if (i + 1 < correlation.size())
        {
            candidate.add(tail[i], -1.0);
            candidate.add(tail[i + windowFrames]);
        }
    }

    const auto best = std::ranges::max_element(correlation);
    if (*best < 0.8 || best == correlation.begin() || best + 1 == correlation.end())
        return std::nullopt;
    const auto peak = static_cast<int>(best - correlation.begin());
    // Ignore the immediate peak neighborhood, but reject similarly strong competing offsets.
    constexpr int peakNeighborhood = 24; // 0.5 ms at 48 kHz.
    for (std::size_t i = 0; i < correlation.size(); ++i)
        if (std::abs(static_cast<int>(i) - peak) > peakNeighborhood && correlation[i] >= *best * 0.98)
            return std::nullopt;
    return peak - static_cast<int>(maxShift);
}
} // namespace

NamRepeatAlignment measureNamValidationRepeat(std::span<const float> source, std::span<const float> response, int onsetOffset)
{
    if (source.size() < 2 * repeatFrames || source.size() != response.size()
        || onsetOffset < -static_cast<int>(maxShift) || onsetOffset > static_cast<int>(maxShift))
        return {};
    const auto first = source.first(repeatFrames);
    if (!std::ranges::equal(first, source.last(repeatFrames)))
        return {};

    const auto [start, energy] = validationWindow(first);
    if (energy < 1.0e-8 * windowFrames)
        return {};
    const auto head = static_cast<std::size_t>(static_cast<int>(start) + onsetOffset);
    const auto tail = response.size() - repeatFrames + head;
    if (tail - maxShift + windowFrames + 2 * maxShift > response.size())
        return { true, std::nullopt };
    return { true, matchWindow(response.subspan(head, windowFrames), response.subspan(tail - maxShift, windowFrames + 2 * maxShift)) };
}
} // namespace cyfrin
