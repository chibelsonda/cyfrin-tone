#include "features/effects/filters/AcousticSimulator.h"

namespace cyfrin
{
namespace
{
struct ModeDefinition { float frequency, q, gain; };

// Low air resonance followed by two broader soundboard and back resonances.
constexpr std::array profiles {
    std::array { ModeDefinition { 109.0f, 4.2f, 0.32f }, ModeDefinition { 212.0f, 2.9f, 0.43f },
                 ModeDefinition { 385.0f, 2.2f, 0.24f } },
    std::array { ModeDefinition { 91.0f, 5.1f, 0.57f }, ModeDefinition { 166.0f, 3.2f, 0.49f },
                 ModeDefinition { 306.0f, 2.3f, 0.29f } }
};

struct ShapeBand { float frequency, q, gain, airRange; };
constexpr std::array shapeBands {
    ShapeBand { 690.0f, 0.92f, -3.5f, 0.0f },
    ShapeBand { 2350.0f, 1.1f, -4.0f, 0.0f },
    ShapeBand { 5100.0f, 0.77f, -2.0f, 11.0f }
};
constexpr float cutQ = 0.70710678f;
constexpr float wetGain = 0.88f;

ResonantResponse lowCutResponse(double rate) noexcept
{
    return ResonantResponse::design(rate, 62.0f, cutQ, ResonantMode::highPass);
}

ResonantResponse highCutResponse(double rate) noexcept
{
    return ResonantResponse::design(rate, 9700.0f, cutQ, ResonantMode::lowPass);
}

ResonantResponse modeResponse(double rate, ModeDefinition mode) noexcept
{
    return ResonantResponse::design(rate, mode.frequency, mode.q, ResonantMode::bandPass);
}

float shapeGain(ShapeBand band, float air) noexcept
{
    return band.gain + band.airRange * (air * 0.01f);
}

Stereo processStage(ResonantStage& stage, const ResonantResponse& response, Stereo input) noexcept
{
    return stage.process(input, response.warpedFrequency, response.damping, response.taps);
}
} // namespace

AcousticSimulator::Response AcousticSimulator::response(double rate, Controls controls) noexcept
{
    Response result { lowCutResponse(rate), highCutResponse(rate), {}, {}, {},
                      controls.body * 0.01f, controls.mix * 0.01f };
    for (std::size_t i = 0; i < shapeBands.size(); ++i)
    {
        const auto band = shapeBands[i];
        result.shape[i] = PeakingStage::response(rate, band.frequency, band.q, shapeGain(band, controls.air));
    }
    const auto& profile = profiles[index(controls.voice)];
    for (std::size_t i = 0; i < profile.size(); ++i)
    {
        result.modes[i] = modeResponse(rate, profile[i]);
        result.gains[i] = profile[i].gain;
    }
    return result;
}

double AcousticSimulator::Response::magnitudeDb(double rate, double frequency) const noexcept
{
    const auto warped = prewarpFrequency(rate, frequency);
    std::complex<double> resonances {};
    for (std::size_t i = 0; i < modes.size(); ++i)
        resonances += static_cast<double>(gains[i]) * modes[i].transfer(warped);
    auto wet = static_cast<double>(wetGain) * (1.0 + static_cast<double>(body) * resonances);
    wet *= lowCut.transfer(warped) * highCut.transfer(warped);
    for (const auto& band : shape)
        wet *= band.transfer(warped);
    return 20.0 * std::log10(std::abs((1.0 - mix) + static_cast<double>(mix) * wet));
}

void AcousticSimulator::prepare(double rate) noexcept
{
    lowCutStage.reset();
    highCutStage.reset();
    lowCut = lowCutResponse(rate);
    highCut = highCutResponse(rate);
    for (std::size_t i = 0; i < shapeBands.size(); ++i)
        shape[i].prepare(rate, shapeBands[i].frequency, shapeBands[i].q);
    for (std::size_t v = 0; v < profiles.size(); ++v)
    {
        for (std::size_t i = 0; i < modeCount; ++i)
        {
            const auto definition = profiles[v][i];
            auto& mode = voices[v][i];
            mode.stage.reset();
            mode.response = modeResponse(rate, definition);
            mode.gain = definition.gain;
        }
    }
    for (auto* control : { &body, &voice, &mix })
        setSpeed(*control, 14.0f, rate);
    configure(defaults(), true);
}

void AcousticSimulator::configure(const Values& values, bool immediate) noexcept
{
    const auto air = param(values, Param::acousticSimulatorAir);
    for (std::size_t i = 0; i < shapeBands.size(); ++i)
        shape[i].configure(shapeGain(shapeBands[i], air), immediate);
    update(body, param(values, Param::acousticSimulatorBody) * 0.01f, immediate);
    update(voice, static_cast<float>(index(acousticVoice(param(values, Param::acousticSimulatorVoice)))), immediate);
    update(mix, param(values, Param::acousticSimulatorMix) * 0.01f, immediate);
}

Stereo AcousticSimulator::process(Stereo input) noexcept
{
    auto conditioned = processStage(lowCutStage, lowCut, input);
    for (auto& band : shape)
        conditioned = band.process(conditioned);
    conditioned = processStage(highCutStage, highCut, conditioned);

    std::array<Stereo, voiceCount> resonances {};
    for (std::size_t v = 0; v < voices.size(); ++v)
    {
        for (auto& mode : voices[v])
        {
            const auto output = processStage(mode.stage, mode.response, conditioned);
            for (std::size_t channel = 0; channel < input.size(); ++channel)
                resonances[v][channel] += mode.gain * output[channel];
        }
    }
    const auto shapeAmount = body.next();
    const auto selected = voice.next();
    const auto wet = mix.next();
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        const auto resonated = std::lerp(resonances[0][channel], resonances[1][channel], selected);
        input[channel] = std::lerp(input[channel], wetGain * (conditioned[channel] + shapeAmount * resonated), wet);
    }
    return input;
}
} // namespace cyfrin
