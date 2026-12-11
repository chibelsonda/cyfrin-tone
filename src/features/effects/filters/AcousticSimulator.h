#pragma once

#include "core/dsp/PeakingStage.h"
#include "core/dsp/ResonantStage.h"

namespace cyfrin
{
enum class AcousticVoice { concert, jumbo };
inline constexpr std::array acousticVoiceNames { "Concert", "Jumbo" };
constexpr auto index(AcousticVoice voice) noexcept { return static_cast<std::size_t>(voice); }
constexpr auto acousticVoice(float choice) noexcept { return choice >= 0.5f ? AcousticVoice::jumbo : AcousticVoice::concert; }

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

    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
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
