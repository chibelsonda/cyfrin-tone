#include "features/analyzer/SignalCapture.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
static_assert(std::atomic<float>::is_always_lock_free && std::atomic<unsigned>::is_always_lock_free);

int windowSize(float rate) noexcept
{
    int size = 4096;
    while (rate > 24000.0f && size < SignalCapture::maximumWindow)
    {
        size *= 2;
        rate *= 0.5f;
    }
    return size;
}

void copyWindow(const auto& history, auto& destination, int position, int size) noexcept
{
    const auto end = std::copy(history.begin() + position, history.begin() + size, destination.begin());
    std::copy_n(history.begin(), position, end);
}
} // namespace

struct SignalCapture::Tap
{
    void publish(float sampleRate) noexcept
    {
        const auto slot = queue.write(1);
        if (slot.blockSize1 == 0)
            return;
        auto& frame = pending[static_cast<std::size_t>(slot.startIndex1)];
        copyWindow(history.left, frame.left, position, size);
        if (stereo)
            copyWindow(history.right, frame.right, position, size);
        frame.size = size;
        frame.rate = sampleRate;
        frame.session = producerSession;
        frame.stereo = stereo;
    }

    static constexpr int capacity = 3;
    juce::AbstractFifo queue { capacity };
    std::array<Frame, capacity> pending;
    Frame history;
    unsigned producerSession = 0;
    int size = 0, position = 0, untilFrame = 0;
    bool stereo = false;
};

SignalCapture::SignalCapture() = default;
SignalCapture::~SignalCapture() = default;

void SignalCapture::setSampleRate(double sampleRate) noexcept
{
    const auto valid = std::isfinite(sampleRate) && sampleRate >= 8000.0 && sampleRate <= 384000.0;
    rate.store(valid ? static_cast<float>(sampleRate) : 0.0f, std::memory_order_relaxed);
    session.fetch_add(2, std::memory_order_release);
}

void SignalCapture::setEnabled(bool enabled)
{
    if (enabled && !taps.front())
        taps = { std::make_unique<Tap>(), std::make_unique<Tap>() };
    if (enabled != ((generation() & 1u) != 0))
        session.fetch_add(1, std::memory_order_release);
}

void SignalCapture::push(Source source, const float* left, const float* right, int frames) noexcept
{
    const auto current = generation();
    if ((current & 1u) == 0 || left == nullptr)
        return;
    const auto sampleRate = rate.load(std::memory_order_relaxed);
    if (sampleRate == 0.0f)
        return;

    auto& tap = *taps[static_cast<std::size_t>(source)];
    if (tap.producerSession != current || tap.stereo != (right != nullptr))
    {
        tap.producerSession = current;
        tap.stereo = right != nullptr;
        tap.size = windowSize(sampleRate);
        tap.position = 0;
        tap.untilFrame = tap.size;
    }
    for (int offset = 0; offset < frames;)
    {
        const auto count = std::min({ frames - offset, tap.size - tap.position, tap.untilFrame });
        std::copy_n(left + offset, count, tap.history.left.begin() + tap.position);
        if (right != nullptr)
            std::copy_n(right + offset, count, tap.history.right.begin() + tap.position);
        offset += count;
        tap.position = (tap.position + count) % tap.size;
        tap.untilFrame -= count;
        if (tap.untilFrame == 0)
        {
            tap.publish(sampleRate);
            tap.untilFrame = tap.size / 4;
        }
    }
}

bool SignalCapture::readLatest(Source source, Frame& destination) noexcept
{
    const auto current = generation();
    auto* tap = taps[static_cast<std::size_t>(source)].get();
    if (tap == nullptr)
        return false;
    const auto slots = tap->queue.read(tap->queue.getNumReady());
    if (slots.blockSize1 == 0 || (current & 1u) == 0)
        return false;
    const auto last = slots.blockSize2 > 0 ? slots.startIndex2 + slots.blockSize2 - 1
                                           : slots.startIndex1 + slots.blockSize1 - 1;
    const auto& frame = tap->pending[static_cast<std::size_t>(last)];
    if (frame.session != current)
        return false;
    std::copy_n(frame.left.begin(), frame.size, destination.left.begin());
    if (frame.stereo)
        std::copy_n(frame.right.begin(), frame.size, destination.right.begin());
    destination.size = frame.size;
    destination.rate = frame.rate;
    destination.stereo = frame.stereo;
    destination.session = frame.session;
    return generation() == current;
}
} // namespace cyfrin
