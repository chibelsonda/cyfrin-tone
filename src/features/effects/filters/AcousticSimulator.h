#pragma once

#include "core/dsp/PeakingStage.h"
#include "core/dsp/ResonantStage.h"

namespace cyfrin
{
/// Selects the modeled concert or jumbo response.
enum class AcousticVoice { concert, jumbo };
inline constexpr std::array acousticVoiceNames { "Concert", "Jumbo" };
constexpr auto index(AcousticVoice voice) noexcept { return static_cast<std::size_t>(voice); }
constexpr auto acousticVoice(float choice) noexcept { return choice >= 0.5f ? AcousticVoice::jumbo : AcousticVoice::concert; }

/**
 * @brief Filter-based guitar voicing with selectable acoustic body response.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class AcousticSimulator
{
    static constexpr std::size_t modeCount = 3;
    static constexpr std::size_t shapeCount = 3;
    static constexpr std::size_t voiceCount = acousticVoiceNames.size();

public:
    struct Controls
    {
        float body, air, mix;
        AcousticVoice voice;
        bool operator==(const Controls&) const = default;
    };

    struct Response
    {
        ResonantResponse lowCut, highCut;
        std::array<PeakingStage::Response, shapeCount> shape;
        std::array<ResonantResponse, modeCount> modes;
        std::array<float, modeCount> gains;
        float body, mix;

        double magnitudeDb(double rate, double frequency) const noexcept;
    };

    static Response response(double rate, Controls controls) noexcept;

    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update voice, air, body, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Shape the guitar through the selected body response and mix with the input.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    struct Mode
    {
        ResonantStage stage;
        ResonantResponse response;
        float gain;
    };

    ResonantStage lowCutStage, highCutStage;
    ResonantResponse lowCut {}, highCut {};
    std::array<PeakingStage, shapeCount> shape;
    std::array<std::array<Mode, modeCount>, voiceCount> voices {};
    Smoother body, voice, mix;
};
} // namespace cyfrin
