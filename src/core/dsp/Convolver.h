#pragma once

#include <array>
#include <complex>
#include <cstddef>
#include <span>
#include <vector>

namespace cyfrin
{
/**
 * @brief Uniform frequency-domain partitioned convolution with overlap-add.
 *
 * prepare() allocates history and transforms the impulse. Each call consumes one
 * sample and returns the delayed output. Large partitions spread some older
 * spectrum products over the input block to reduce work at the FFT boundary.
 * @tparam PartitionSize Input samples per partition and algorithmic latency.
 */
template<std::size_t PartitionSize>
class PartitionedConvolver
{
public:
    static constexpr std::size_t partitionSize = PartitionSize;
    static constexpr std::size_t maximumSamples = 8192;
    /**
     * @brief Partition the impulse, precompute its spectra, and allocate convolution history.
     * @param impulse Mono samples at the processing rate.
     * @param limit Maximum response length in samples.
     * @pre Prepare off the audio callback.
     */
    void prepare(std::span<const float> impulse, std::size_t limit = maximumSamples);
    /// Clear valid history and use the supplied sample phase to stagger partition work.
    void reset(std::size_t phase = 0) noexcept;
    /// Set the first partition gain and the linear multiplier applied to each subsequent partition.
    void setDecay(float firstGain, float gainPerPartition) noexcept;
    /// Consume one linear-amplitude sample and return the delayed overlap-add output.
    float process(float input) noexcept;

private:
    static constexpr std::size_t fftSize = partitionSize * 2;
    static constexpr bool spreadLateWork = partitionSize >= 1024;
    using Spectrum = std::array<std::complex<float>, fftSize>;
    /// Run the in-place partition transform in the requested direction with prepared tables.
    void transform(Spectrum& values, bool inverse) const noexcept;
    /// Multiply one history spectrum by its impulse partition and add the scaled result to the current accumulation.
    void accumulatePartition(std::size_t partition, float gain) noexcept;
    /// Advance the preplanned delayed partitions without waiting for the next full input partition.
    void scheduleLatePartitions() noexcept;
    /// Complete the current input partition and prepare the next output block.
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
extern template class PartitionedConvolver<64>;
extern template class PartitionedConvolver<128>;
extern template class PartitionedConvolver<1024>;

} // namespace cyfrin
