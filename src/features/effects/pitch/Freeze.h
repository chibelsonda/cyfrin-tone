#pragma once

#include "core/dsp/SpectralFrames.h"

#include <atomic>

namespace cyfrin
{
/**
 * @brief Spectral hold that sustains a captured analysis frame.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Freeze final : private SpectralFrames
{
public:
    /// Whether spectral hold is ready, waiting for an anchor frame, or holding.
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
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /// Discard held spectral state and clear the analysis and reconstruction history.
    void reset() noexcept;
    /**
     * @brief Update hold state, return mix, and release time.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Advance spectral capture and the hold envelope while preserving dry alignment.
     * @param input One stereo frame in linear amplitude.
     * @param enabled Normalized effect engagement in [0, 1].
     * @return The held return and dry audio combined at the analysis delay.
     */
    Stereo process(Stereo input, float enabled) noexcept;
    State state() const noexcept { return status.load(std::memory_order_relaxed); }

private:
    struct Partial { std::size_t end; double phase, advance; };
    /// Choose the live or held spectrum for this analysis frame and apply phase evolution to the held bins.
    bool renderSpectrum(std::span<Band> bands) noexcept override;
    /// Store amplitudes and phase progression from the current analysis as the basis of a held return.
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
