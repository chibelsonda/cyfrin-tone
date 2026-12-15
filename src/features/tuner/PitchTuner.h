#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <optional>

namespace cyfrin
{
/// Standalone tuner worker that estimates pitch from bounded audio blocks and publishes recent notes to interested views.
class PitchTuner final : private juce::Thread
{
public:
    static constexpr double referenceAHz = 440.0;

    /// Detected note and its frequency and tuning deviation.
    struct Note
    {
        int midiNote;
        float hertz, cents;
    };

    PitchTuner();
    ~PitchTuner() override;

    /// Initialize the detector and worker for the processing sample rate in Hz.
    void prepare(double rate);
    /// Stop the worker and release its resources outside the audio callback.
    void release();
    // Pair these calls on the UI thread for each visible tuner.
    /// Register a display consumer so the callback can supply samples.
    void addReader() noexcept;
    /// Remove a display consumer and allow acquisition to stop when none remain.
    void removeReader() noexcept;
    bool isPrepared() const noexcept { return prepared.load(std::memory_order_acquire); }
    /// Read the latest valid pitch reading, if available.
    std::optional<Note> note() const noexcept;
    /// Submit linear mono samples from the audio callback into preallocated analysis storage.
    void push(const float* samples, int frames) noexcept;

private:
    static constexpr int windowSize = 1536;
    static constexpr int queueSize = 3;
    using Window = std::array<float, windowSize>;

    struct Frame
    {
        Window samples;
        unsigned session;
    };
    struct Result
    {
        unsigned session;
        float hertz;
    };

    void enqueue(unsigned session) noexcept;
    void changeSession() noexcept;
    /// Analyze queued audio frames and publish a pitch reading from the worker.
    void run() override;

    std::atomic<bool> prepared { false };
    // Odd sessions are active. A new session discards frames from a previous activation.
    std::atomic<unsigned> session { 0 };
    int readers = 0;
    std::atomic<Result> result { Result {} };
    juce::AbstractFifo queue { queueSize };
    std::array<Frame, queueSize> pending {};
    Window history {};
    unsigned producerSession = 0;
    int writeIndex = 0, framesUntilAnalysis = windowSize;
    int decimation = 1, decimationPhase = 0, hopSize = 1;
    double analysisRate = 0.0;
    float filterCoefficient = 0.0f, firstPole = 0.0f, secondPole = 0.0f;
};
} // namespace cyfrin
