#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <memory>
#include <span>

namespace cyfrin
{
class SignalCapture
{
public:
    enum class Source { input, output };
    static constexpr int maximumWindow = 32768;

    struct Frame
    {
        std::array<float, maximumWindow> left, right;
        float rate = 0.0f;
        int size = 0;
        bool stereo = false;
        unsigned session = 0;

        std::span<const float> leftSamples() const noexcept { return std::span(left).first(static_cast<std::size_t>(size)); }
        std::span<const float> rightSamples() const noexcept
        {
            return std::span(right).first(stereo ? static_cast<std::size_t>(size) : 0);
        }
    };

    SignalCapture();
    ~SignalCapture();

    void setSampleRate(double sampleRate) noexcept;
    void setEnabled(bool enabled);
    unsigned generation() const noexcept { return session.load(std::memory_order_acquire); }
    void push(Source source, const float* left, const float* right, int frames) noexcept;
    bool readLatest(Source source, Frame& destination) noexcept;

private:
    struct Tap;
    std::array<std::unique_ptr<Tap>, 2> taps;
    std::atomic<float> rate { 0.0f };
    // Odd generations capture audio. Changes invalidate queued frames without clearing a FIFO from either thread.
    std::atomic<unsigned> session { 0 };
};
} // namespace cyfrin
