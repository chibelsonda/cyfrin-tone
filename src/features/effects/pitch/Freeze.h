#pragma once

#include "core/dsp/SpectralFrames.h"

#include <atomic>

namespace cyfrin
{
class Freeze final : private SpectralFrames
{
public:
    enum class State { ready, waiting, holding };
    static constexpr const char* stateName(State state) noexcept
    {
        switch (state)
        {
            case State::waiting: return "Waiting for input";
            case State::holding: return "Holding";
            case State::ready: return "Ready";
        }
        return "Ready";
    }
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float enabled) noexcept;
    State state() const noexcept { return status.load(std::memory_order_relaxed); }

private:
    struct Partial { std::size_t end; double phase, advance; };
    bool renderSpectrum(std::span<Band> bands) noexcept override;
    void capture(std::span<const Band> bands) noexcept;

    std::vector<Band> previous, held;
    std::vector<float> energy;
    std::vector<int> peaks;
    std::vector<Partial> partials;
    std::atomic<State> status { State::ready };
    Smoother mix;
    double rate = 48000.0;
    float envelope = 0.0f, attackStep = 1.0f, releaseStep = 1.0f;
    float lastRelease = 0.0f, previousLevel = 0.0f;
    std::size_t captureLead = 0;
    bool requested = false, caught = false;
};
} // namespace cyfrin
