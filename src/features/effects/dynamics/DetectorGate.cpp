#include "features/effects/dynamics/DetectorGate.h"

namespace cyfrin
{
namespace
{
struct TimingParameters
{
    Param threshold, attack, hold, release, range, hysteresis;
};

constexpr std::array timing {
    TimingParameters { Param::standardGateThreshold, Param::standardGateAttack, Param::standardGateHold,
                       Param::standardGateRelease, Param::standardGateRange, Param::standardGateHysteresis },
    TimingParameters { Param::hardGateThreshold, Param::hardGateAttack, Param::hardGateHold,
                       Param::hardGateRelease, Param::hardGateRange, Param::hardGateHysteresis },
    TimingParameters { Param::studioGateThreshold, Param::studioGateAttack, Param::studioGateHold,
                       Param::studioGateRelease, Param::studioGateRange, Param::studioGateHysteresis },
    TimingParameters { Param::keyedGateThreshold, Param::keyedGateAttack, Param::keyedGateHold,
                       Param::keyedGateRelease, Param::keyedGateRange, Param::keyedGateHysteresis },
};
} // namespace

void DetectorGate::prepare(double sampleRate) noexcept
{
    *this = DetectorGate(mode);
    rate = sampleRate;
    peakRetention = 1.0f - timeCoefficient(mode == Mode::hard ? 3.0f : 12.0f, rate);
    for (auto* value : { &opening, &closing, &attenuation, &highPass, &lowPass, &keyGain, &linkBlend })
        setSpeed(*value, 10.0f, rate);
    for (auto& choice : keyBlend)
        setSpeed(choice, 10.0f, rate);
    configure(defaults(), true);
}

void DetectorGate::configure(const Values& values, bool immediate) noexcept
{
    const auto& ids = timing[static_cast<std::size_t>(mode)];
    const auto threshold = param(values, ids.threshold);
    update(opening, dbToGain(threshold), immediate);
    update(closing, dbToGain(threshold - param(values, ids.hysteresis)), immediate);
    update(attenuation, dbToGain(-param(values, ids.range)), immediate);
    attack = timeCoefficient(param(values, ids.attack), rate);
    release = timeCoefficient(param(values, ids.release), rate);
    holdSamples = static_cast<unsigned>(std::lround(0.001 * rate * param(values, ids.hold)));

    float hp = 0.0f, lp = static_cast<float>(rate), senseDb = 0.0f, averagingMs = 7.0f;
    bool link = true;
    float source = 0.0f;
    switch (mode)
    {
        case Mode::standard: break;
        case Mode::hard:
            hp = param(values, Param::hardGateHighPass);
            lp = param(values, Param::hardGateLowPass);
            senseDb = 0.24f * (param(values, Param::hardGateSensitivity) - 50.0f);
            break;
        case Mode::studio:
            hp = param(values, Param::studioGateHighPass);
            lp = param(values, Param::studioGateLowPass);
            rms = param(values, Param::studioGateDetector) >= 0.5f;
            averagingMs = param(values, Param::studioGateAverage);
            source = param(values, Param::studioGateSource);
            link = param(values, Param::studioGateLink) >= 0.5f;
            break;
        case Mode::keyed:
            hp = param(values, Param::keyedGateHighPass);
            lp = param(values, Param::keyedGateLowPass);
            rms = param(values, Param::keyedGateDetector) >= 0.5f;
            source = param(values, Param::keyedGateSource);
            senseDb = param(values, Param::keyedGateTrim);
            break;
    }
    update(highPass, lowpassCoefficient(std::min(hp, lp * 0.8f), rate), immediate);
    update(lowPass, lp >= rate ? 1.0f : lowpassCoefficient(lp, rate), immediate);
    update(keyGain, dbToGain(senseDb), immediate);
    keySource = static_cast<GateKeySource>(std::lround(source));
    for (std::size_t i = 0; i < keyBlend.size(); ++i)
        update(keyBlend[i], i == static_cast<std::size_t>(keySource) ? 1.0f : 0.0f, immediate);
    update(linkBlend, link ? 1.0f : 0.0f, immediate);
    averaging = timeCoefficient(averagingMs, rate);
}

Stereo DetectorGate::process(Stereo input, const GateKeys& keys, Stereo audio) noexcept
{
    const auto trim = keyGain.next();
    const std::array choices { input, keys.dry, keys.splitAvailable ? keys.split : input,
                              keys.externalAvailable ? keys.external : input };
    keyAvailable = (keySource != GateKeySource::split || keys.splitAvailable)
                && (keySource != GateKeySource::external || keys.externalAvailable);
    Stereo key {};
    for (std::size_t i = 0; i < choices.size(); ++i)
    {
        const auto blend = trim * keyBlend[i].next();
        key[0] += blend * choices[i][0];
        key[1] += blend * choices[i][1];
    }
    const auto levels = detector.process(key, averaging, peakRetention, highPass.next(), lowPass.next(), rms);
    detectorPeak = std::max(levels[0], levels[1]);
    lastOpening = opening.next();
    lastClosing = closing.next();
    const auto minimumGain = attenuation.next();
    const auto apply = [&](Channel& channel, float level)
    {
        const auto open = channel.hold.update(level >= lastOpening, level < lastClosing, holdSamples);
        return channel.gain.process(open ? 1.0f : minimumGain, attack, release);
    };
    const auto shared = apply(linked, detectorPeak);
    if (mode != Mode::studio)
    {
        lastGain = shared;
        return { audio[0] * shared, audio[1] * shared };
    }

    const auto link = linkBlend.next();
    const auto left = std::lerp(apply(independent[0], levels[0]), shared, link);
    const auto right = std::lerp(apply(independent[1], levels[1]), shared, link);
    lastGain = std::min(left, right);
    return { audio[0] * left, audio[1] * right };
}

GateReadings DetectorGate::readings() const noexcept
{
    return { detectorLevelDb(detectorPeak), detectorLevelDb(lastOpening), detectorLevelDb(lastClosing),
             -detectorLevelDb(lastGain), -180.0f, linked.hold.active(), keySource, keyAvailable };
}
} // namespace cyfrin
