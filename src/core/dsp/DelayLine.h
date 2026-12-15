#pragma once

#include <cstddef>
#include <vector>

namespace cyfrin
{
/// Preallocated mono ring history for delay taps and feedback filters. The processing owner controls both reads and writes.
class DelayLine
{
public:
    /**
     * @brief Allocate and zero the sample history.
     * @param capacity Number of stored samples. Must be positive.
     * @pre Prepare off the audio callback, with no concurrent access.
     */
    void prepare(std::size_t capacity);
    /// Invalidate the history in constant time. Reads of unwritten samples return silence.
    void reset() noexcept;
    /// Read at a whole-sample age relative to the write point. The newest committed sample has age one.
    float readSample(std::size_t delay) const noexcept;
    /**
     * @brief Read at a fractional age with linear interpolation.
     * @param delay Age in samples, within the prepared history.
     */
    float read(float delay) const noexcept;
    /// Read with cubic Hermite interpolation. The caller leaves room for one newer and two older samples.
    float readCubic(float delay) const noexcept;
    /**
     * @brief Read a fractional tap, push the new state, and return the all-pass output.
     * @param input Current sample in linear amplitude.
     * @param delay Fractional age in samples.
     * @param coefficient Feedback coefficient with magnitude below one.
     */
    float allPass(float input, float delay, float coefficient) noexcept;
    /// Write one sample and advance the ring position. Very small samples are flushed to zero.
    void push(float input) noexcept;
private:
    std::vector<float> data;
    std::size_t position = 0, validSamples = 0;
};
} // namespace cyfrin
