#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <optional>

namespace cyfrin
{
class PitchTuner final : private juce::Thread
{
public:
    static constexpr double referenceAHz = 440.0;

    struct Note
    {
        int midiNote;
        float hertz, cents;
    };

    PitchTuner();
    ~PitchTuner() override;

    void prepare(double rate);
    void release();
    // Pair these calls on the UI thread for each visible tuner.
    void addReader() noexcept;
    void removeReader() noexcept;
    bool isPrepared() const noexcept { return prepared.load(std::memory_order_acquire); }
    std::optional<Note> note() const noexcept;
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
