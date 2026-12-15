#pragma once

#include <array>
#include <atomic>
#include <type_traits>

namespace cyfrin
{
/**
 * @brief Exchanges complete, trivially copyable snapshots across a real-time boundary.
 *
 * Use one serialized publisher and one reader. The reader gets the latest
 * available snapshot and may skip intermediate publications. Carry revisions
 * in the payload when an intermediate change must still be observable.
 * @tparam Snapshot Value copied into the handoff buffers.
 */
template<typename Snapshot>
class RealtimeSnapshot
{
    static_assert(std::is_trivially_copyable_v<Snapshot>);
    static_assert(std::atomic<unsigned>::is_always_lock_free);

public:
    /// Copy into the publisher-owned buffer and make it available to the single consumer.
    void publish(const Snapshot& value) noexcept
    {
        buffers[writeSlot] = value;
        writeSlot = pending.exchange(writeSlot | updated, std::memory_order_acq_rel) & indexMask;
    }

    /// Adopt a newer buffer if published, otherwise return a copy of the current snapshot. Only one consumer may call this function.
    Snapshot read() noexcept
    {
        if ((pending.load(std::memory_order_relaxed) & updated) != 0)
            readSlot = pending.exchange(readSlot, std::memory_order_acq_rel) & indexMask;
        return buffers[readSlot];
    }

private:
    // Reader and writer each own one buffer. The third is exchanged atomically at handoff.
    static constexpr unsigned indexMask = 3;
    static constexpr unsigned updated = 4;
    std::array<Snapshot, 3> buffers {};
    std::atomic<unsigned> pending { 1 };
    unsigned readSlot = 0, writeSlot = 2;
};
} // namespace cyfrin
