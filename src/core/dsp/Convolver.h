#pragma once

#include <array>
#include <complex>
#include <cstddef>
#include <span>
#include <vector>

namespace cyfrin
{
template<std::size_t PartitionSize>
class PartitionedConvolver
{
public:
    static constexpr std::size_t partitionSize = PartitionSize;
    static constexpr std::size_t maximumSamples = 8192;
    void prepare(std::span<const float> impulse, std::size_t limit = maximumSamples);
    void reset(std::size_t phase = 0) noexcept;
    void setDecay(float firstGain, float gainPerPartition) noexcept;
    float process(float input) noexcept;

private:
    static constexpr std::size_t fftSize = partitionSize * 2;
    static constexpr bool spreadLateWork = partitionSize >= 1024;
    using Spectrum = std::array<std::complex<float>, fftSize>;
    void transform(Spectrum& values, bool inverse) const noexcept;
    void accumulatePartition(std::size_t partition, float gain) noexcept;
    void scheduleLatePartitions() noexcept;
    void processPartition() noexcept;

    std::array<std::complex<float>, fftSize / 2> roots {};
    std::array<std::size_t, fftSize> reversed {};
    std::vector<Spectrum> filters;
    std::vector<Spectrum> history;
    Spectrum sum {};
    std::array<float, partitionSize> incoming {}, outgoing {}, overlap {};
    std::size_t position = 0;
    std::size_t historyPosition = 0;
    std::size_t validPartitions = 0;
    float firstGain = 1.0f, gainPerPartition = 1.0f;
    std::size_t nextPartition = 1;
    float activeFirstGain = 1.0f, activeStep = 1.0f, scheduledGain = 1.0f;
    bool scheduled = false;
};

using Convolver = PartitionedConvolver<128>;
extern template class PartitionedConvolver<128>;
extern template class PartitionedConvolver<1024>;

std::vector<float> cabinetImpulse(double sampleRate);
} // namespace cyfrin
