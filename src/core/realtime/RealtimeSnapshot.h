#pragma once

#include <array>
#include <atomic>
#include <type_traits>

namespace cyfrin
{
// One serialized publisher and one real-time reader. Intermediate publications may be skipped.
template<typename Snapshot>
class RealtimeSnapshot
{
    static_assert(std::is_trivially_copyable_v<Snapshot>);
    static_assert(std::atomic<unsigned>::is_always_lock_free);

public:
    void publish(const Snapshot& value) noexcept
    {
        buffers[writeSlot] = value;
        writeSlot = pending.exchange(writeSlot | updated, std::memory_order_acq_rel) & indexMask;
    }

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
