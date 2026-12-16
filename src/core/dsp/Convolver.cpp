#include "core/dsp/Convolver.h"

#include <signalsmith-linear/fft.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
/// Multiply the independent frequency bins, preserving the packed real DC and Nyquist bins.
/// The destination, filter, and saved input occupy disjoint buffers.
template<class Spectrum>
#if defined(__has_attribute)
#if defined(__linux__) && defined(__x86_64__) && __has_attribute(target_clones)
[[gnu::target_clones("avx2", "default")]]
#endif
#endif
void addSpectralProduct(Spectrum& __restrict sum, const Spectrum& __restrict filter,
                        const Spectrum& __restrict input, float gain) noexcept
{
    sum.real.front() += filter.real.front() * input.real.front() * gain;
    sum.imag.front() += filter.imag.front() * input.imag.front() * gain;
    for (std::size_t bin = 1; bin < sum.real.size(); ++bin)
    {
        const auto real = filter.real[bin] * input.real[bin] - filter.imag[bin] * input.imag[bin];
        const auto imag = filter.real[bin] * input.imag[bin] + filter.imag[bin] * input.real[bin];
        sum.real[bin] += real * gain;
        sum.imag[bin] += imag * gain;
    }
}
} // namespace

/// Real FFT plan and scratch storage allocated during preparation.
template<std::size_t PartitionSize, bool UseRealTransform>
struct PartitionedConvolver<PartitionSize, UseRealTransform>::RealTransform
{
    signalsmith::linear::RealFFT<float> fft { fftSize };
    std::array<float, fftSize> time {};
};

template<std::size_t PartitionSize, bool UseRealTransform>
PartitionedConvolver<PartitionSize, UseRealTransform>::PartitionedConvolver() = default;

template<std::size_t PartitionSize, bool UseRealTransform>
PartitionedConvolver<PartitionSize, UseRealTransform>::~PartitionedConvolver() = default;

template<std::size_t PartitionSize, bool UseRealTransform>
PartitionedConvolver<PartitionSize, UseRealTransform>::PartitionedConvolver(const PartitionedConvolver& other)
    : roots(other.roots), reversed(other.reversed), filterStorage(other.filterStorage), filters(other.filters),
      history(other.history), sum(other.sum),
      realTransform(other.realTransform != nullptr ? std::make_unique<RealTransform>() : nullptr),
      incoming(other.incoming), outgoing(other.outgoing), overlap(other.overlap), position(other.position),
      historyPosition(other.historyPosition), validPartitions(other.validPartitions), firstGain(other.firstGain),
      gainPerPartition(other.gainPerPartition), nextPartition(other.nextPartition), activeFirstGain(other.activeFirstGain),
      activeStep(other.activeStep), scheduledGain(other.scheduledGain), scheduled(other.scheduled)
{
    // The forward and inverse transforms overwrite their scratch storage before reading it.
}

template<std::size_t PartitionSize, bool UseRealTransform>
PartitionedConvolver<PartitionSize, UseRealTransform>::PartitionedConvolver(PartitionedConvolver&&) noexcept = default;

template<std::size_t PartitionSize, bool UseRealTransform>
auto PartitionedConvolver<PartitionSize, UseRealTransform>::operator=(PartitionedConvolver&&) noexcept
    -> PartitionedConvolver& = default;

template<std::size_t PartitionSize, bool UseRealTransform>
void PartitionedConvolver<PartitionSize, UseRealTransform>::prepare(std::span<const float> impulse, std::size_t limit)
{
    if constexpr (UseRealTransform)
        realTransform = std::make_unique<RealTransform>();
    else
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
    }

    const auto count = std::min(impulse.size(), limit);
    auto prepared = std::make_shared<std::vector<StoredSpectrum>>(
        std::max<std::size_t>(1, (count + partitionSize - 1) / partitionSize));
    history.resize(prepared->size());
    for (std::size_t partition = 0; partition < prepared->size(); ++partition)
    {
        std::array<float, partitionSize> buffer {};
        const auto first = partition * partitionSize;
        const auto samples = impulse.subspan(first, std::min(partitionSize, count - first));
        if (count == 0)
            buffer.front() = 1.0f;
        for (std::size_t i = 0; i < samples.size(); ++i)
            buffer[i] = std::isfinite(samples[i]) ? samples[i] : 0.0f;
        forwardTransform((*prepared)[partition], buffer);
    }
    filterStorage = std::move(prepared);
    filters = *filterStorage;
    setDecay(1.0f, 1.0f);
    reset();
}

template<std::size_t PartitionSize, bool UseRealTransform>
void PartitionedConvolver<PartitionSize, UseRealTransform>::reset(std::size_t phase) noexcept
{
    // Prime the first FFT with silence. Its leading zeros offset the earlier boundary.
    position = phase % partitionSize;
    std::fill_n(incoming.begin(), position, 0.0f);
    outgoing.fill(0);
    overlap.fill(0);
    historyPosition = validPartitions = 0;
    scheduled = false;
}

template<std::size_t PartitionSize, bool UseRealTransform>
void PartitionedConvolver<PartitionSize, UseRealTransform>::setDecay(float first, float step) noexcept
{
    firstGain = first;
    gainPerPartition = step;
}

template<std::size_t PartitionSize, bool UseRealTransform>
void PartitionedConvolver<PartitionSize, UseRealTransform>::forwardTransform(StoredSpectrum& destination,
    std::span<const float, partitionSize> input) noexcept
{
    if constexpr (UseRealTransform)
    {
        destination.hasSignal = std::ranges::any_of(input, [](float sample) { return sample != 0.0f; });
        if (!destination.hasSignal)
            return;
        auto& work = *realTransform;
        std::copy(input.begin(), input.end(), work.time.begin());
        std::fill(work.time.begin() + partitionSize, work.time.end(), 0.0f);
        work.fft.fft(work.time.data(), destination.real.data(), destination.imag.data());
    }
    else
    {
        std::copy(input.begin(), input.end(), destination.begin());
        std::fill(destination.begin() + partitionSize, destination.end(), std::complex<float> {});
        transform(destination, false);
    }
}

template<std::size_t PartitionSize, bool UseRealTransform>
void PartitionedConvolver<PartitionSize, UseRealTransform>::transform(Spectrum& values, bool inverse) const noexcept
    requires (!UseRealTransform)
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
                const auto product = values[start + i + half] * twiddle;
                const auto base = values[start + i];
                values[start + i] = base + product;
                values[start + i + half] = base - product;
            }
        }
    }
}

template<std::size_t PartitionSize, bool UseRealTransform>
void PartitionedConvolver<PartitionSize, UseRealTransform>::accumulatePartition(std::size_t partition, float gain) noexcept
{
    const auto& filter = filters[partition];
    const auto previousIndex = (historyPosition >= partition ? historyPosition : historyPosition + history.size()) - partition;
    const auto& previous = history[previousIndex];
    if constexpr (UseRealTransform)
    {
        if (filter.hasSignal && previous.hasSignal)
        {
            addSpectralProduct(sum, filter, previous, gain);
            sum.hasSignal = true;
        }
    }
    else
        for (std::size_t bin = 0; bin <= fftSize / 2; ++bin)
            sum[bin] += (filter[bin] * previous[bin]) * gain;
}

template<std::size_t PartitionSize, bool UseRealTransform>
void PartitionedConvolver<PartitionSize, UseRealTransform>::scheduleLatePartitions() noexcept
{
    if (position == 0 || !scheduled)
    {
        scheduled = true;
        sum = {};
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

template<std::size_t PartitionSize, bool UseRealTransform>
void PartitionedConvolver<PartitionSize, UseRealTransform>::processPartition() noexcept
{
    forwardTransform(history[historyPosition], incoming);

    validPartitions = std::min(validPartitions + 1, history.size());
    if constexpr (spreadLateWork)
        accumulatePartition(0, activeFirstGain);
    else
    {
        sum = {};
        auto gain = firstGain;
        for (std::size_t partition = 0; partition < validPartitions; ++partition)
        {
            accumulatePartition(partition, gain);
            gain *= gainPerPartition;
        }
    }
    if constexpr (UseRealTransform)
    {
        if (sum.hasSignal)
            realTransform->fft.ifft(sum.real.data(), sum.imag.data(), realTransform->time.data());
        else
            // processPartition still adds the overlap from the previous block below.
            realTransform->time.fill(0.0f);
    }
    else
    {
        for (std::size_t bin = 1; bin < fftSize / 2; ++bin)
            sum[fftSize - bin] = std::conj(sum[bin]);
        transform(sum, true);
    }

    const auto sample = [&](std::size_t i)
    {
        if constexpr (UseRealTransform)
            return realTransform->time[i];
        else
            return sum[i].real();
    };
    constexpr auto normalize = 1.0f / static_cast<float>(fftSize);
    for (std::size_t i = 0; i < partitionSize; ++i)
    {
        outgoing[i] = sample(i) * normalize + overlap[i];
        overlap[i] = sample(i + partitionSize) * normalize;
    }
    if (++historyPosition == history.size())
        historyPosition = 0;
}

template<std::size_t PartitionSize, bool UseRealTransform>
float PartitionedConvolver<PartitionSize, UseRealTransform>::process(float input) noexcept
{
    if (filterStorage == nullptr)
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

template class PartitionedConvolver<64>;
template class PartitionedConvolver<64, true>;
template class PartitionedConvolver<128>;
template class PartitionedConvolver<128, true>;
template class PartitionedConvolver<1024>;

} // namespace cyfrin
