#include "features/effects/delay/TapeEcho.h"

#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float maximumMilliseconds = 2000.0f;
constexpr float wowMilliseconds = 2.8f;
constexpr float flutterMilliseconds = 0.24f;
} // namespace

void TapeEcho::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    reset();
    tape.prepare(samplesPerMillisecond, 420.0f, maximumMilliseconds + wowMilliseconds + flutterMilliseconds);
    playbackCoefficient = lowpassCoefficient(5100.0f, sampleRate);
    bassCoefficient = lowpassCoefficient(140.0f, sampleRate);

    wowMotion.prepare(sampleRate);
    flutterMotion.prepare(sampleRate);
    wowMotion.configure(0.58f, 15.0f, true);
    flutterMotion.configure(8.3f, 40.0f, true);
    for (auto* control : { &feedback, &wow, &flutter, &headroom, &mix })
        setSpeed(*control, 20.0f, sampleRate);
    headroom.setImmediate(1.2f);
}

void TapeEcho::reset() noexcept
{
    tape.reset();
    playbackLow = outputLow = {};
}

void TapeEcho::configure(const Values& values, double bpm, bool immediate) noexcept
{
    tape.setTarget(delayMilliseconds(values, tapeEchoTiming, bpm) * samplesPerMillisecond, immediate);
    update(feedback, param(values, Param::tapeFeedback) * 0.01f, immediate);
    update(wow, param(values, Param::tapeWow) * 0.01f * wowMilliseconds * samplesPerMillisecond, immediate);
    update(flutter, param(values, Param::tapeFlutter) * 0.01f * flutterMilliseconds * samplesPerMillisecond, immediate);
    update(headroom, std::lerp(1.2f, 0.25f, param(values, Param::tapeDrive) * 0.01f), immediate);
    update(mix, param(values, Param::tapeMix) * 0.01f, immediate);
}

Stereo TapeEcho::process(Stereo input, float sendGain) noexcept
{
    const auto slow = wowMotion.next();
    const auto fast = flutterMotion.next();
    const auto wowDepth = wow.next();
    const auto flutterDepth = flutter.next();
    auto echoes = tape.read({ wowDepth * slow[0] + flutterDepth * fast[0],
                              wowDepth * slow[1] + flutterDepth * fast[1] });
    const auto regeneration = feedback.next();
    const auto ceiling = headroom.next();
    const auto blend = mix.next();
    Stereo recorded;
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        const auto playback = playbackLow[channel].process(echoes[channel], playbackCoefficient);
        const auto recordInput = input[channel] * sendGain + regeneration * playback;
        recorded[channel] = ceiling * std::tanh(recordInput / ceiling);
        echoes[channel] = playback - outputLow[channel].process(playback, bassCoefficient);
    }
    tape.push(recorded);
    return mixWithTail(input, echoes, blend, sendGain);
}
} // namespace cyfrin
