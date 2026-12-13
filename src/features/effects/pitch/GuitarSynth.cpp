#include "features/effects/pitch/GuitarSynth.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr float inputFloor = 0.0015f;
constexpr float maximumAmplitude = 0.38f;
constexpr float silence = 1.0e-5f;

// Round the oscillator discontinuities over the samples on either side of each edge.
float bandlimitedStep(float phase, float increment) noexcept
{
    if (phase < increment)
    {
        const auto t = phase / increment - 1.0f;
        return -t * t;
    }
    if (phase > 1.0f - increment)
    {
        const auto t = (phase - 1.0f) / increment + 1.0f;
        return t * t;
    }
    return 0.0f;
}

float oscillator(float phase, float increment, float saw, float pulse) noexcept
{
    const auto sine = std::max(0.0f, 1.0f - saw - pulse);
    auto sample = sine > 0.0f ? sine * std::sin(2.0f * std::numbers::pi_v<float> * phase) : 0.0f;
    if (saw > 0.0f || pulse > 0.0f)
    {
        const auto edge = bandlimitedStep(phase, increment);
        const auto pulsePhase = phase < 0.5f ? phase + 0.5f : phase - 0.5f;
        sample += saw * (2.0f * phase - 1.0f - edge);
        sample += pulse * ((phase < 0.5f ? 1.0f : -1.0f) + edge - bandlimitedStep(pulsePhase, increment));
    }
    return sample;
}
} // namespace

void GuitarSynth::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    lockFrames = static_cast<unsigned>(0.004 * rate);
    muteFrames = static_cast<unsigned>(0.016 * rate);
    release = timeCoefficient(22.0f, rate);
    attackMs = 0.0f;
    for (auto* control : { &sawWeight, &pulseWeight, &cutoff, &mix })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
    reset();
}

void GuitarSynth::reset() noexcept
{
    voices = {};
    for (auto& voice : voices)
    {
        voice.tracker.prepare(rate);
        setSpeed(voice.increment, 3.0f, rate);
    }
}

void GuitarSynth::configure(const Values& values, bool immediate) noexcept
{
    const auto waveform = std::lround(param(values, Param::guitarSynthWave));
    update(sawWeight, waveform == 1 ? 1.0f : 0.0f, immediate);
    update(pulseWeight, waveform == 2 ? 1.0f : 0.0f, immediate);
    update(cutoff, lowpassCoefficient(param(values, Param::guitarSynthCutoff), rate), immediate);
    update(mix, param(values, Param::guitarSynthMix) * 0.01f, immediate);
    if (const auto milliseconds = param(values, Param::guitarSynthAttack); milliseconds != attackMs)
    {
        attackMs = milliseconds;
        attack = timeCoefficient(attackMs, rate);
    }
}

Stereo GuitarSynth::process(Stereo input, float enabled) noexcept
{
    const auto filter = cutoff.next();
    const auto saw = sawWeight.next();
    const auto pulse = pulseWeight.next();
    const auto amount = enabled * mix.next();
    for (std::size_t channel = 0; channel < voices.size(); ++channel)
    {
        auto& voice = voices[channel];
        const auto [hertz, level] = voice.tracker.process(input[channel]);
        voice.quietFrames = std::abs(input[channel]) < inputFloor ? std::min(voice.quietFrames + 1, muteFrames) : 0;
        const auto voiced = hertz > 0.0f && level > inputFloor && voice.quietFrames < muteFrames;
        const auto nearCandidate = std::abs(hertz - voice.candidate) <= 0.045f * voice.candidate;
        voice.stableFrames = voiced && nearCandidate ? std::min(voice.stableFrames + 1, lockFrames) : 0;
        voice.candidate = voiced ? hertz : 0.0f;
        const auto locked = voiced && voice.stableFrames == lockFrames;
        const auto target = locked ? std::min(maximumAmplitude, 1.35f * (level - inputFloor)) : 0.0f;
        const auto coefficient = target > voice.envelope ? attack : release;
        if (locked)
            update(voice.increment, static_cast<float>(hertz / rate), voice.envelope <= silence);
        voice.envelope += coefficient * (target - voice.envelope);

        float wet = 0.0f;
        if (voice.envelope > silence)
        {
            const auto increment = voice.increment.next();
            auto sample = oscillator(voice.phase, increment, saw, pulse);
            voice.phase += increment;
            if (voice.phase >= 1.0f)
                voice.phase -= 1.0f;
            for (auto& pole : voice.lowpass)
                sample = pole.process(sample, filter);
            wet = voice.envelope * sample;
        }
        else if (!locked)
        {
            voice.envelope = 0.0f;
            voice.lowpass = {};
        }
        input[channel] = std::lerp(input[channel], wet, amount);
    }
    return input;
}
} // namespace cyfrin
