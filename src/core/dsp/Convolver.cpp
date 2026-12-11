#include "core/dsp/Convolver.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
std::complex<float> complexProduct(std::complex<float> a, std::complex<float> b) noexcept
{
    return { a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real() };
}
}

template<std::size_t PartitionSize>
void PartitionedConvolver<PartitionSize>::prepare(std::span<const float> impulse, std::size_t limit)
{
    for (std::size_t i = 0; i < roots.size(); ++i)
        roots[i] = std::polar(1.0f, -2.0f * std::numbers::pi_v<float> * static_cast<float>(i)
                                   / static_cast<float>(fftSize));
    for (std::size_t i = 0; i < reversed.size(); ++i)
    {
        auto source = i;
        auto destination = std::size_t {};
        for (auto bit = fftSize; bit > 1; bit >>= 1u)
        {
            destination = (destination << 1u) | (source & 1u);
            source >>= 1u;
        }
        reversed[i] = destination;
    }

    const auto count = std::min(impulse.size(), limit);
    filters.assign(std::max<std::size_t>(1, (count + partitionSize - 1) / partitionSize), Spectrum {});
    history.resize(filters.size());
    if (count == 0)
        filters.front()[0] = 1.0f;
    for (std::size_t i = 0; i < count; ++i)
        filters[i / partitionSize][i % partitionSize] = std::isfinite(impulse[i]) ? impulse[i] : 0.0f;
    for (auto& filter : filters)
        transform(filter, false);
    setDecay(1.0f, 1.0f);
    reset();
}

template<std::size_t PartitionSize>
void PartitionedConvolver<PartitionSize>::reset(std::size_t phase) noexcept
{
    // Prime the first FFT with silence. Its leading zeros offset the earlier boundary.
    position = phase % partitionSize;
    std::fill_n(incoming.begin(), position, 0.0f);
    outgoing.fill(0);
    overlap.fill(0);
    historyPosition = validPartitions = 0;
    scheduled = false;
}

template<std::size_t PartitionSize>
void PartitionedConvolver<PartitionSize>::setDecay(float first, float step) noexcept
{
    firstGain = first;
    gainPerPartition = step;
}

template<std::size_t PartitionSize>
void PartitionedConvolver<PartitionSize>::transform(Spectrum& values, bool inverse) const noexcept
{
    for (std::size_t i = 0; i < fftSize; ++i)
        if (i < reversed[i])
            std::swap(values[i], values[reversed[i]]);
    for (std::size_t span = 2; span <= fftSize; span *= 2)
    {
        const auto half = span / 2;
        for (std::size_t start = 0; start < fftSize; start += span)
        {
            for (std::size_t i = 0; i < half; ++i)
            {
                const auto root = roots[i * (fftSize / span)];
                const auto twiddle = inverse ? std::conj(root) : root;
                const auto product = spreadLateWork ? complexProduct(values[start + i + half], twiddle)
                                                    : values[start + i + half] * twiddle;
                const auto base = values[start + i];
                values[start + i] = base + product;
                values[start + i + half] = base - product;
            }
        }
    }
}

template<std::size_t PartitionSize>
void PartitionedConvolver<PartitionSize>::accumulatePartition(std::size_t partition, float gain) noexcept
{
    const auto& filter = filters[partition];
    const auto previousIndex = (historyPosition >= partition ? historyPosition : historyPosition + history.size()) - partition;
    const auto& previous = history[previousIndex];
    for (std::size_t bin = 0; bin <= fftSize / 2; ++bin)
    {
        const auto product = spreadLateWork ? complexProduct(filter[bin], previous[bin]) : filter[bin] * previous[bin];
        sum[bin] += product * gain;
    }
}

template<std::size_t PartitionSize>
void PartitionedConvolver<PartitionSize>::scheduleLatePartitions() noexcept
{
    if (position == 0 || !scheduled)
    {
        scheduled = true;
        sum.fill({});
        activeFirstGain = firstGain;
        activeStep = gainPerPartition;
        nextPartition = 1;
        scheduledGain = activeFirstGain * activeStep;
    }
    // Past input spectra are ready before the current FFT. Spread their products across its input block.
    const auto available = std::min(validPartitions, filters.size() - 1);
    const auto target = available * (position + 1) / partitionSize;
    while (nextPartition <= target)
    {
        accumulatePartition(nextPartition++, scheduledGain);
        scheduledGain *= activeStep;
    }
}

template<std::size_t PartitionSize>
void PartitionedConvolver<PartitionSize>::processPartition() noexcept
{
    auto& newest = history[historyPosition];
    newest.fill({});
    std::copy(incoming.begin(), incoming.end(), newest.begin());
    transform(newest, false);

    validPartitions = std::min(validPartitions + 1, history.size());
    if constexpr (spreadLateWork)
        accumulatePartition(0, activeFirstGain);
    else
    {
        sum.fill({});
        auto gain = firstGain;
        for (std::size_t partition = 0; partition < validPartitions; ++partition)
        {
            accumulatePartition(partition, gain);
            gain *= gainPerPartition;
        }
    }
    for (std::size_t bin = 1; bin < fftSize / 2; ++bin)
        sum[fftSize - bin] = std::conj(sum[bin]);
    transform(sum, true);
    constexpr auto normalize = 1.0f / static_cast<float>(fftSize);
    for (std::size_t i = 0; i < partitionSize; ++i)
    {
        outgoing[i] = sum[i].real() * normalize + overlap[i];
        overlap[i] = sum[i + partitionSize].real() * normalize;
    }
    if (++historyPosition == history.size())
        historyPosition = 0;
}

template<std::size_t PartitionSize>
float PartitionedConvolver<PartitionSize>::process(float input) noexcept
{
    if (filters.empty())
        return input;
    if constexpr (spreadLateWork)
        scheduleLatePartitions();
    const auto output = outgoing[position];
    incoming[position++] = input;
    if (position == partitionSize)
    {
        processPartition();
        position = 0;
    }
    return output;
}

template class PartitionedConvolver<128>;
template class PartitionedConvolver<1024>;

std::vector<float> cabinetImpulse(double sampleRate)
{
    if (!std::isfinite(sampleRate) || sampleRate < 8000 || sampleRate > 192000)
        sampleRate = 48000;
    const auto size = static_cast<std::size_t>(sampleRate * 0.027);
    std::vector<float> impulse(size);
    float cone = 0.0f, air = 0.0f, dc = 0.0f;
    const auto alpha = [sampleRate](double hz)
    {
        return static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * hz / sampleRate));
    };
    const auto coneAlpha = alpha(4700);
    const auto airAlpha = alpha(3150);
    const auto dcAlpha = alpha(60);
    constexpr std::array<double, 5> reflectionTime { 0.00048, 0.00091, 0.00166, 0.00285, 0.00455 };
    constexpr std::array<float, 5> reflectionLevel { 0.30f, -0.25f, 0.20f, -0.11f, 0.065f };
    for (std::size_t i = 0; i < size; ++i)
    {
        const auto time = static_cast<double>(i) / sampleRate;
        auto source = i == 0 ? 0.84f : 0.0f;
        for (std::size_t reflection = 0; reflection < reflectionTime.size(); ++reflection)
            if (i == static_cast<std::size_t>(std::round(reflectionTime[reflection] * sampleRate)))
                source += reflectionLevel[reflection];
        source += static_cast<float>((0.010 * std::sin(2 * std::numbers::pi * 118 * time) * std::exp(-330 * time)
                                    + 0.013 * std::sin(2 * std::numbers::pi * 920 * time) * std::exp(-560 * time))
                                     * 48000 / sampleRate);
        cone += coneAlpha * (source - cone);
        air += airAlpha * (cone - air);
        dc += dcAlpha * (air - dc);
        const auto taper = static_cast<float>(std::min(1.0, (static_cast<double>(size - i) / sampleRate) * 250.0));
        impulse[i] = (air - dc) * taper;
    }
    return impulse;
}
} // namespace cyfrin
