#pragma once

#include <array>
#include <complex>
#include <cstddef>
#include <span>
#include <vector>

namespace cyfrin
{
class Convolver
{
public:
    static constexpr std::size_t partitionSize = 128;
    static constexpr std::size_t maximumSamples = 8192;
    void prepare(std::span<const float> impulse);
    void reset() noexcept;
    float process(float input) noexcept;

private:
    static constexpr std::size_t fftSize = partitionSize * 2;
    using Spectrum = std::array<std::complex<float>, fftSize>;
    void transform(Spectrum& values, bool inverse) const noexcept;
    void processPartition() noexcept;

    std::array<std::complex<float>, fftSize / 2> roots {};
    std::array<std::size_t, fftSize> reversed {};
    std::vector<Spectrum> filters;
    std::vector<Spectrum> history;
    Spectrum sum {};
    std::array<float, partitionSize> incoming {}, outgoing {}, overlap {};
    std::size_t position = 0;
    std::size_t historyPosition = 0;
};

std::vector<float> cabinetImpulse(double sampleRate);
} // namespace cyfrin
