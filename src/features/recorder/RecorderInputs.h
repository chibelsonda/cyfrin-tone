#pragma once

namespace cyfrin
{
/// Maximum enabled inputs published by the standalone player to the Recorder.
inline constexpr int maximumRecorderInputs = 16;

/// A mono input or a consecutive stereo pair in the device callback's enabled-channel order.
struct RecorderInputRange
{
    int first = 0;
    int channels = 1;

    /// Check that the assignment fits the supported device input count.
    constexpr bool available(int inputs) const noexcept
    {
        return inputs >= 0 && inputs <= maximumRecorderInputs && first >= 0
            && (channels == 1 || channels == 2) && first <= inputs - channels;
    }

    /// Check whether two validated assignments use any of the same hardware channels.
    constexpr bool overlaps(RecorderInputRange other) const noexcept
    {
        return first < other.first + other.channels && other.first < first + channels;
    }
};
} // namespace cyfrin
