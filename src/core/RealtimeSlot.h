#pragma once

#include <array>
#include <atomic>
#include <memory>

namespace cyfrin
{
// One serialized publisher and one audio consumer. Reset requires the consumer to be stopped.
template<class Resource>
class RealtimeSlot
{
public:
    RealtimeSlot() = default;
    ~RealtimeSlot() { reset({}); }
    RealtimeSlot(const RealtimeSlot&) = delete;
    RealtimeSlot& operator=(const RealtimeSlot&) = delete;

    void reset(std::unique_ptr<Resource> replacement) noexcept
    {
        collect();
        delete pending.exchange(nullptr, std::memory_order_acq_rel);
        delete active;
        delete incoming;
        active = replacement.release();
        incoming = nullptr;
        nextRetirement = 0;
    }

    void publish(std::unique_ptr<Resource> replacement) noexcept
    {
        if (replacement != nullptr)
        {
            collect();
            delete pending.exchange(replacement.release(), std::memory_order_acq_rel);
        }
    }

    bool begin() noexcept
    {
        if (incoming == nullptr && retired[nextRetirement].load(std::memory_order_acquire) == nullptr)
        {
            incoming = pending.exchange(nullptr, std::memory_order_acq_rel);
            return incoming != nullptr;
        }
        return false;
    }

    void finish() noexcept
    {
        retired[nextRetirement].store(active, std::memory_order_release);
        nextRetirement = (nextRetirement + 1) % retired.size();
        active = incoming;
        incoming = nullptr;
    }

    Resource& current() const noexcept { return *active; }
    Resource* replacement() const noexcept { return incoming; }

private:
    void collect() noexcept
    {
        for (auto& resource : retired)
            delete resource.exchange(nullptr, std::memory_order_acq_rel);
    }

    static_assert(std::atomic<Resource*>::is_always_lock_free);
    std::atomic<Resource*> pending { nullptr };
    // A publication during a fade may be applied immediately after that fade finishes.
    std::array<std::atomic<Resource*>, 2> retired {};
    Resource* active = nullptr;
    Resource* incoming = nullptr;
    std::size_t nextRetirement = 0;
};
} // namespace cyfrin
