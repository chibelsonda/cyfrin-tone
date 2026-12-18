#pragma once

#include <span>

namespace cyfrin
{
/// Callback-borrowed input gain spans and optional output delay in frames per rendered sample.
/// The latency trace follows route changes even when they land partway through a callback.
struct RigInputTap
{
    /// Borrowed writable stereo destination and capacity in sample frames for one portion of a recording tap.
    struct Span { float* left = nullptr; float* right = nullptr; std::size_t frames = 0; };
    Span first, second;
    std::size_t offset = 0;
    std::span<int> latency {};
    /// Optional full-block destinations for aligned pre-fader paths and post-trim merges.
    /// Indices are stable graph IDs. The caller owns the buffers until processRack returns.
    std::span<Span> paths {}, merges {};
    /// Optional isolated post-fader monitor pair. Borrow only after consuming aliased device inputs.
    Span auxiliary {};
};
} // namespace cyfrin
