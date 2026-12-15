#pragma once

#include "core/serialization/Wave.h"

#include <stop_token>

namespace cyfrin
{
/**
 * @brief Prepare a comparison clip at the monitor rate while preserving its channel layout.
 * @param audio Owned mono or stereo PCM with matching channel lengths and a rate from 22.05 to 192 kHz.
 * @param rate Output sample rate in Hz in the same supported range.
 * @param stop Cancellation token checked before conversion and between output blocks.
 * @throws std::runtime_error If canceled or the clip's format or length is unsupported.
 * @note Call on a worker. Preparation allocates the output and resampling storage.
 */
Wave resampleComparison(Wave audio, unsigned rate, std::stop_token stop);
} // namespace cyfrin
