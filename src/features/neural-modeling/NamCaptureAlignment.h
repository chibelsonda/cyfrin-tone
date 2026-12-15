#pragma once

#include <optional>
#include <span>

namespace cyfrin
{
/// Relative sample offset between the opening and closing validation passages of a standard v3 return.
struct NamRepeatAlignment
{
    bool referenceRepeats = false;
    std::optional<int> offset;
};

/**
 * @brief Compare identical validation material near the start and end of an already format-checked pair.
 * @param source Mono standard-length v3 training signal at 48 kHz.
 * @param response Same-length mono hardware return at 48 kHz.
 * @param onsetOffset Estimated return offset from the two sync pulses, in samples.
 * @note Allocates FFT scratch buffers. Call only on a file worker.
 */
NamRepeatAlignment measureNamValidationRepeat(std::span<const float> source, std::span<const float> response, int onsetOffset);
} // namespace cyfrin
