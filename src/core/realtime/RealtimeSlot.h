#pragma once

#include <array>
#include <atomic>
#include <memory>

namespace cyfrin
{
/**
 * @brief Transfers prepared resources to the audio thread for crossfading.
 *
 * One serialized publisher owns construction and reclamation. The audio
 * consumer calls begin() and finish() to adopt a replacement, then leaves the
 * previous resource in a retirement slot for the publisher to collect. The
 * consumer can also keep one previous resource for a bounded drain.
 * @tparam Resource A prepared DSP resource owned by this slot after publication.
 */
template<class Resource>
class RealtimeSlot
{
public:
    RealtimeSlot() = default;
    ~RealtimeSlot() { reset({}); }
    RealtimeSlot(const RealtimeSlot&) = delete;
    RealtimeSlot& operator=(const RealtimeSlot&) = delete;

    /// @pre Call on the publisher with the consumer stopped.
    void reset(std::unique_ptr<Resource> replacement) noexcept
    {
        collect();
        delete pending.exchange(nullptr, std::memory_order_acq_rel);
        delete active;
        delete incoming;
        delete draining;
        active = replacement.release();
        incoming = nullptr;
        draining = nullptr;
        nextRetirement = 0;
    }

    /// Publisher thread only. Reclaims retired and superseded resources.
    void publish(std::unique_ptr<Resource> replacement) noexcept
    {
        if (replacement != nullptr)
        {
            collect();
            delete pending.exchange(replacement.release(), std::memory_order_acq_rel);
        }
    }

    /// Audio thread only. Returns true when a replacement can begin its crossfade.
    bool begin() noexcept
    {
        if (incoming == nullptr && retired[nextRetirement].load(std::memory_order_acquire) == nullptr)
        {
            incoming = pending.exchange(nullptr, std::memory_order_acq_rel);
            return incoming != nullptr;
        }
        return false;
    }

    /// Audio thread only. Complete the crossfade started by a successful begin().
    void finish() noexcept
    {
        retired[nextRetirement].store(active, std::memory_order_release);
        nextRetirement = (nextRetirement + 1) % retired.size();
        active = incoming;
        incoming = nullptr;
    }

    /// Audio thread only. Promote the replacement and keep the old processor, if the previous tail can be retired.
    bool finishKeepingPrevious() noexcept
    {
        if (incoming == nullptr || !retireDraining())
            return false;
        draining = active;
        active = incoming;
        incoming = nullptr;
        return true;
    }

    /// Audio thread only. Queue the previous processor for publisher-side reclamation when space is available.
    bool retireDraining() noexcept
    {
        if (draining == nullptr)
            return true;
        if (retired[nextRetirement].load(std::memory_order_acquire) != nullptr)
            return false;
        retired[nextRetirement].store(draining, std::memory_order_release);
        draining = nullptr;
        nextRetirement = (nextRetirement + 1) % retired.size();
        return true;
    }

    Resource& current() const noexcept { return *active; }
    Resource* replacement() const noexcept { return incoming; }
    /// Audio thread only. Return the old processor held for its drain, when present.
    Resource* previous() const noexcept { return draining; }

private:
    /// Destroy resources retired by the processing owner. Run on the serialized control publisher.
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
    Resource* draining = nullptr;
    std::size_t nextRetirement = 0;
};
} // namespace cyfrin
