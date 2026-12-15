#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <memory>
#include <span>

namespace cyfrin
{
/**
 * @brief Transfers recent input and output time-domain windows to analysis views.
 *
 * The audio callback produces frames and the UI consumes the latest available
 * window. Generation changes discard stale frames when views close or the
 * sampling rate changes.
 */
class SignalCapture
{
public:
    /// Choose the input or output signal tap.
    enum class Source { input, output };
    static constexpr int maximumWindow = 32768;

    /// Bounded copied snapshot with a processing sample rate in Hz and mono or stereo sample spans.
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

    /// Publish the sample rate in Hz for future capture frames.
    void setSampleRate(double sampleRate) noexcept;
    /// Enable or disable submission from the audio callback and advance the capture generation as needed.
    void setEnabled(bool enabled);
    unsigned generation() const noexcept { return session.load(std::memory_order_acquire); }
    /// Submit samples from the audio thread to the selected tap. Input pointers remain borrowed for the duration of this call.
    void push(Source source, const float* left, const float* right, int frames) noexcept;
    /// Copy a newly available frame for the selected tap to the consumer. Return false if no new frame is available.
    bool readLatest(Source source, Frame& destination) noexcept;

private:
    struct Tap;
    std::array<std::unique_ptr<Tap>, 2> taps;
    std::atomic<float> rate { 0.0f };
    // Odd generations capture audio. Changes invalidate queued frames without clearing a FIFO from either thread.
    std::atomic<unsigned> session { 0 };
};
} // namespace cyfrin
