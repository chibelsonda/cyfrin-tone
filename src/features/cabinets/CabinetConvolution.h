#pragma once

#include "core/dsp/Convolver.h"

#include <array>
#include <string_view>

namespace cyfrin
{
/// Available cabinet partition sizes and response length tradeoffs.
enum class CabinetConvolution { standard, lowLatency, extended };

using LowLatencyConvolver = PartitionedConvolver<64>;
constexpr std::size_t maximumCabinetImpulseSamples = 32768;

/// Stable convolution mode ID, display name, and partition and response limits.
struct CabinetConvolutionInfo
{
    CabinetConvolution mode;
    const char* id;
    const char* name;
    std::size_t partitionSize;
    std::size_t impulseSamples;
};

inline constexpr std::array cabinetConvolutionModes {
    CabinetConvolutionInfo { CabinetConvolution::standard, "standard", "Standard",
                             Convolver::partitionSize, Convolver::maximumSamples },
    CabinetConvolutionInfo { CabinetConvolution::lowLatency, "low-latency", "Low Latency",
                             LowLatencyConvolver::partitionSize, Convolver::maximumSamples },
    CabinetConvolutionInfo { CabinetConvolution::extended, "extended", "Extended IR",
                             Convolver::partitionSize, maximumCabinetImpulseSamples }
};

/// Return the shared metadata for a valid cabinet convolution mode.
constexpr const CabinetConvolutionInfo& cabinetConvolutionInfo(CabinetConvolution mode) noexcept
{
    return cabinetConvolutionModes[static_cast<std::size_t>(mode)];
}
} // namespace cyfrin
