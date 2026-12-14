#pragma once

namespace cyfrin
{
// The standalone holder serializes access with the device manager's audio callback lock.
class AudioPeakHold final
{
public:
    struct Reading
    {
        float peak = 0.0f;
        bool clipped = false;
    };

    static constexpr int holdSeconds = 2;
    // Include the positive rail of a signed 16-bit input normalized to floating point.
    static constexpr float clipLevel = 32767.0f / 32768.0f;

    void setSampleRate(double sampleRate) noexcept;
    void setEnabled(bool enabled) noexcept;
    void processInput(const float* const* channels, int channelCount, int frames) noexcept;
    void processOutput(const float* const* channels, int channelCount, int frames) noexcept;
    Reading input() const noexcept;
    Reading output() const noexcept;

private:
    struct Hold
    {
        float peak = 0.0f;
        int peakFrames = 0, clipFrames = 0;
        Reading reading() const noexcept { return { peak, clipFrames > 0 }; }
    };

    void process(Hold& hold, const float* const* channels, int channelCount, int frames) const noexcept;

    Hold inputHold, outputHold;
    int holdFrames = 0;
    bool enabled = false;
};
} // namespace cyfrin
