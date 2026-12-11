#include "core/Effects.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr auto pi = std::numbers::pi_v<float>;
float param(const Values& values, Param id) noexcept { return values[index(id)]; }
void update(Smoother& smoother, float value, bool immediate) noexcept
{
    smoother.target = value;
    if (immediate)
        smoother.setImmediate(value);
}
void setSpeed(Smoother& smoother, float milliseconds, double rate) noexcept
{
    smoother.coefficient = timeCoefficient(milliseconds, rate);
}

float saturate(float value) noexcept
{
    const auto limited = std::clamp(value, -3.0f, 3.0f);
    const auto square = limited * limited;
    return limited * (27.0f + square) / (27.0f + 9.0f * square);
}
} // namespace

float dbToGain(float decibels) noexcept { return std::exp(decibels * 0.11512925465f); }
float timeCoefficient(float milliseconds, double rate) noexcept
{
    return static_cast<float>(-std::expm1(-1000.0 / (milliseconds * rate)));
}
float lowpassCoefficient(float frequency, double rate) noexcept
{
    return static_cast<float>(-std::expm1(-2.0 * std::numbers::pi * frequency / rate));
}
float keepNormal(float sample) noexcept { return std::abs(sample) < 1.0e-20f ? 0.0f : sample; }

float Smoother::next() noexcept
{
    const auto difference = target - current;
    current = std::abs(difference) < 1.0e-7f ? target : current + coefficient * difference;
    return current;
}

float OnePole::process(float input, float coefficient) noexcept
{
    value = keepNormal(value + coefficient * (input - value));
    return value;
}

void DelayLine::prepare(std::size_t capacity)
{
    data.assign(capacity, 0.0f);
    position = 0;
}
void DelayLine::reset() noexcept
{
    std::fill(data.begin(), data.end(), 0.0f);
    position = 0;
}
float DelayLine::read(float delay) const noexcept
{
    const auto offset = static_cast<std::size_t>(delay);
    const auto fraction = delay - static_cast<float>(offset);
    const auto first = position >= offset ? position - offset : position + data.size() - offset;
    const auto second = first == 0 ? data.size() - 1 : first - 1;
    return std::lerp(data[first], data[second], fraction);
}
void DelayLine::push(float input) noexcept
{
    data[position] = keepNormal(input);
    if (++position == data.size())
        position = 0;
}

void Dynamics::prepare(double sampleRate) noexcept
{
    *this = Dynamics {};
    rate = sampleRate;
    gateAttack = timeCoefficient(1.4f, rate);
    setSpeed(compressorGain, 3, rate);
    compressorGain.setImmediate(1);
}

void Dynamics::configure(const Values& values) noexcept
{
    gateThreshold = dbToGain(param(values, Param::gateThreshold));
    gateRelease = timeCoefficient(param(values, Param::gateRelease), rate);
    compressorAttack = timeCoefficient(param(values, Param::compAttack), rate);
    compressorRelease = timeCoefficient(param(values, Param::compRelease), rate);
    thresholdDb = param(values, Param::compThreshold);
    ratio = 1 - 1 / param(values, Param::compRatio);
    makeup = dbToGain(param(values, Param::compMakeup));
}

Stereo Dynamics::gate(Stereo samples) noexcept
{
    const auto peak = std::max(std::abs(samples[0]), std::abs(samples[1]));
    gateEnvelope = keepNormal(gateEnvelope + (peak > gateEnvelope ? gateAttack : gateRelease) * (peak - gateEnvelope));
    const auto position = std::clamp((gateEnvelope / gateThreshold - 0.50f) * 1.6f, 0.0f, 1.0f);
    const auto target = position * position * (3 - 2 * position);
    gateGain = keepNormal(gateGain + (target > gateGain ? gateAttack : gateRelease) * (target - gateGain));
    return { samples[0] * gateGain, samples[1] * gateGain };
}

Stereo Dynamics::compress(Stereo samples) noexcept
{
    const auto peak = std::max(std::abs(samples[0]), std::abs(samples[1]));
    const auto coefficient = peak > compressorEnvelope ? compressorAttack : compressorRelease;
    compressorEnvelope = keepNormal(compressorEnvelope + coefficient * (peak - compressorEnvelope));
    const auto above = 20.0f * std::log10(std::max(compressorEnvelope, 1.0e-9f)) - thresholdDb;
    constexpr float halfKnee = 4.0f;
    const auto knee = std::clamp(above + halfKnee, 0.0f, halfKnee * 2);
    const auto reduction = ratio * (knee * knee / (halfKnee * 4) + std::max(0.0f, above - halfKnee));
    compressorGain.target = makeup * dbToGain(-reduction);
    const auto appliedGain = compressorGain.next();
    return { samples[0] * appliedGain, samples[1] * appliedGain };
}

void Nonlinear::prepare(double sampleRate, bool isAmplifier) noexcept
{
    *this = Nonlinear {};
    rate = sampleRate;
    amplifier = isAmplifier;
    const auto innerRate = rate * 4;
    dcCoeff = lowpassCoefficient(22, innerRate);
    lowCoeff = lowpassCoefficient(amplifier ? 285.0f : 590.0f, innerRate);
    highCoeff = lowpassCoefficient(amplifier ? 2400.0f : 2900.0f, innerRate);
    sagCoeff = lowpassCoefficient(11, innerRate);
    guitarCut = lowpassCoefficient(5900, innerRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &level, &tone })
        setSpeed(*control, 12, rate);

    constexpr auto cutoff = 0.107f;
    float sum = 0;
    for (std::size_t i = 0; i < taps; ++i)
    {
        const auto x = static_cast<float>(i) - static_cast<float>(taps / 2);
        const auto phase = 2 * pi * static_cast<float>(i) / static_cast<float>(taps - 1);
        const auto window = 0.42f - 0.5f * std::cos(phase) + 0.08f * std::cos(2 * phase);
        kernel[i] = window * (x == 0 ? 2 * cutoff : std::sin(2 * pi * cutoff * x) / (pi * x));
        sum += kernel[i];
    }
    for (auto& coefficient : kernel)
        coefficient /= sum;
}

void Nonlinear::configure(const Values& values, bool immediate) noexcept
{
    if (amplifier)
    {
        const auto amount = param(values, Param::ampGain) * 0.01f;
        update(gain, 0.95f + 5.4f * amount * amount, immediate);
        update(bass, dbToGain(param(values, Param::ampBass)), immediate);
        update(middle, dbToGain(param(values, Param::ampMiddle)), immediate);
        update(treble, dbToGain(param(values, Param::ampTreble)), immediate);
        update(presence, dbToGain(param(values, Param::ampPresence)), immediate);
        update(sag, param(values, Param::ampSag) * 0.024f, immediate);
        update(level, dbToGain(param(values, Param::ampMaster)), immediate);
    }
    else
    {
        update(gain, 0.95f + 6.8f * param(values, Param::driveGain) * 0.01f, immediate);
        update(tone, lowpassCoefficient(900 + 54 * param(values, Param::driveTone), rate * 4), immediate);
        update(level, dbToGain(param(values, Param::driveLevel)), immediate);
    }
}

Stereo Nonlinear::process(Stereo samples) noexcept
{
    const auto boost = gain.next();
    const auto outputLevel = level.next();
    const auto lowGain = bass.next();
    const auto middleGain = middle.next();
    const auto highGain = treble.next();
    const auto presenceGain = presence.next();
    const auto sagAmount = sag.next();
    const auto toneCoefficient = tone.next();
    for (std::size_t channel = 0; channel < channels.size(); ++channel)
    {
        auto& state = channels[channel];
        for (int step = 1; step <= 4; ++step)
        {
            const auto input = std::lerp(state.previous, samples[channel], static_cast<float>(step) * 0.25f);
            const auto bassBand = state.low.process(input, lowCoeff);
            float shaped;
            if (amplifier)
            {
                const auto supply = 1.0f + sagAmount * state.sag.process(std::abs(input), sagCoeff);
                const auto biased = (input - 0.35f * bassBand) * boost / supply + 0.11f;
                const auto pre = saturate(biased) - saturate(0.11f) + bassBand * 0.35f * lowGain;
                const auto high = pre - state.high.process(pre, highCoeff);
                const auto mid = pre - high - bassBand * 0.35f;
                const auto power = saturate(1.22f * (bassBand * 0.35f * lowGain + mid * middleGain + high * highGain));
                const auto warm = state.tone.process(power, guitarCut);
                shaped = warm + presenceGain * (power - warm);
            }
            else
            {
                const auto edge = (input - 0.68f * bassBand) * boost;
                shaped = saturate(edge * (edge >= 0 ? 1.15f : 0.82f)) + 0.25f * bassBand;
                shaped = state.tone.process(shaped, toneCoefficient) * 0.62f;
            }
            const auto balanced = shaped - state.dc.process(shaped, dcCoeff);
            state.history[state.cursor] = balanced;
            if (++state.cursor == taps)
                state.cursor = 0;
        }

        state.previous = samples[channel];
        float filtered = 0;
        auto cursor = state.cursor;
        for (const auto coefficient : kernel)
        {
            cursor = cursor == 0 ? taps - 1 : cursor - 1;
            filtered += coefficient * state.history[cursor];
        }
        samples[channel] = outputLevel * filtered;
    }
    return samples;
}

void Cabinet::prepare(double sampleRate, std::span<const float> impulse)
{
    rate = sampleRate;
    low = {};
    high = {};
    setSpeed(lowCoefficient, 10, rate);
    setSpeed(highCoefficient, 10, rate);
    for (auto& convolver : convolvers)
        convolver.prepare(impulse);
}
void Cabinet::configure(const Values& values, bool immediate) noexcept
{
    update(lowCoefficient, lowpassCoefficient(param(values, Param::cabLowCut), rate), immediate);
    update(highCoefficient, lowpassCoefficient(param(values, Param::cabHighCut), rate), immediate);
}
Stereo Cabinet::process(Stereo samples) noexcept
{
    const auto lowCut = lowCoefficient.next();
    const auto highCut = highCoefficient.next();
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
    {
        const auto filtered = convolvers[channel].process(samples[channel]);
        samples[channel] = high[channel].process(filtered - low[channel].process(filtered, lowCut), highCut);
    }
    return samples;
}

void Equalizer::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    first = {};
    second = {};
    for (auto& coefficient : coefficients)
        setSpeed(coefficient, 14, rate);
}
void Equalizer::configure(const Values& values, bool immediate) noexcept
{
    const auto omega = 2.0f * pi * param(values, Param::eqFrequency) / static_cast<float>(rate);
    const auto alpha = std::sin(omega) / (2 * param(values, Param::eqQ));
    const auto a = dbToGain(param(values, Param::eqGain) * 0.5f);
    const auto b1 = -2 * std::cos(omega);
    const auto denominator = 1 + alpha / a;
    const std::array target { (1 + alpha * a) / denominator, b1 / denominator,
        (1 - alpha * a) / denominator, b1 / denominator, (1 - alpha / a) / denominator };
    for (std::size_t i = 0; i < target.size(); ++i)
        update(coefficients[i], target[i], immediate);
}
Stereo Equalizer::process(Stereo samples) noexcept
{
    const auto b0 = coefficients[0].next();
    const auto b1 = coefficients[1].next();
    const auto b2 = coefficients[2].next();
    const auto a1 = coefficients[3].next();
    const auto a2 = coefficients[4].next();
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
    {
        const auto output = b0 * samples[channel] + first[channel];
        first[channel] = keepNormal(b1 * samples[channel] - a1 * output + second[channel]);
        second[channel] = keepNormal(b2 * samples[channel] - a2 * output);
        samples[channel] = output;
    }
    return samples;
}

void StereoEcho::prepare(double sampleRate)
{
    rate = sampleRate;
    feedbackLow = {};
    feedbackHigh = {};
    lowCoefficient = lowpassCoefficient(205, rate);
    highCoefficient = lowpassCoefficient(4400, rate);
    for (auto& line : lines)
        line.prepare(static_cast<std::size_t>(rate * 2.7) + 8);
    setSpeed(time, 120, rate);
    setSpeed(feedback, 18, rate);
    setSpeed(mix, 15, rate);
}
void StereoEcho::configure(const Values& values, double bpm, bool immediate) noexcept
{
    constexpr std::array<float, 4> divisions { 1, 0.5f, 0.75f, 1.0f / 3.0f };
    const auto division = static_cast<std::size_t>(std::lround(param(values, Param::delayDivision)));
    const auto milliseconds = param(values, Param::delaySync) > 0.5f
        ? static_cast<float>(60000.0 / bpm) * divisions[division] : param(values, Param::delayTime);
    update(time, milliseconds * 0.001f * static_cast<float>(rate), immediate);
    update(feedback, param(values, Param::delayFeedback) * 0.01f, immediate);
    update(mix, param(values, Param::delayMix) * 0.01f, immediate);
}
Stereo StereoEcho::process(Stereo samples) noexcept
{
    const auto currentTime = time.next();
    const auto amount = feedback.next();
    const auto blend = mix.next();
    const Stereo echo { lines[0].read(currentTime), lines[1].read(currentTime * 1.17f) };
    Stereo color {};
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
        color[channel] = feedbackHigh[channel].process(echo[channel] - feedbackLow[channel].process(echo[channel], lowCoefficient),
                                                       highCoefficient);
    lines[0].push(samples[0] + amount * (0.72f * color[0] + 0.28f * color[1]));
    lines[1].push(samples[1] + amount * (0.72f * color[1] + 0.28f * color[0]));
    return { std::lerp(samples[0], echo[0], blend), std::lerp(samples[1], echo[1], blend) };
}

void Hall::prepare(double sampleRate)
{
    rate = sampleRate;
    damping = {};
    dc = {};
    constexpr std::array times { 0.0297, 0.0351, 0.0397, 0.0433, 0.0479, 0.0531, 0.0593, 0.0671 };
    constexpr std::array diffusionTimes { 0.0061, 0.0089, 0.0107, 0.0143 };
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        lengths[i] = static_cast<float>(std::lround(times[i] * rate));
        lines[i].prepare(static_cast<std::size_t>(lengths[i]) + 2);
        setSpeed(decay[i], 50, rate);
    }
    for (std::size_t i = 0; i < diffusers.size(); ++i)
    {
        diffuserLengths[i] = static_cast<float>(std::lround(diffusionTimes[i] * rate));
        diffusers[i].prepare(static_cast<std::size_t>(diffuserLengths[i]) + 2);
    }
    for (auto& line : predelay)
        line.prepare(static_cast<std::size_t>(rate * 0.025) + 2);
    lowCoefficient = lowpassCoefficient(90, rate);
    setSpeed(dampingCoefficient, 30, rate);
    setSpeed(mix, 15, rate);
}

void Hall::configure(const Values& values, bool immediate) noexcept
{
    const auto rt60 = param(values, Param::reverbDecay);
    for (std::size_t i = 0; i < decay.size(); ++i)
        update(decay[i], std::pow(0.001f, lengths[i] / (static_cast<float>(rate) * rt60)), immediate);
    update(dampingCoefficient, lowpassCoefficient(param(values, Param::reverbDamping), rate), immediate);
    update(mix, param(values, Param::reverbMix) * 0.01f, immediate);
}

Stereo Hall::process(Stereo samples) noexcept
{
    Stereo diffuse = samples;
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
    {
        diffuse[channel] = predelay[channel].read(static_cast<float>(rate * 0.019));
        predelay[channel].push(samples[channel]);
        for (std::size_t stage = 0; stage < 2; ++stage)
        {
            const auto i = channel * 2 + stage;
            const auto delayed = diffusers[i].read(diffuserLengths[i]);
            const auto input = diffuse[channel] + 0.62f * delayed;
            diffuse[channel] = delayed - 0.62f * input;
            diffusers[i].push(input);
        }
    }

    std::array<float, 8> wet {};
    float sum = 0;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        wet[i] = lines[i].read(lengths[i]);
        sum += wet[i];
    }
    const auto damp = dampingCoefficient.next();
    constexpr std::array<float, 8> leftSigns { 1, 1, 1, -1, 1, -1, -1, 1 };
    constexpr std::array<float, 8> rightSigns { 1, -1, 1, 1, -1, 1, 1, 1 };
    Stereo output {};
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const auto reflected = wet[i] - sum * 0.25f;
        const auto filtered = damping[i].process(reflected - dc[i].process(reflected, lowCoefficient), damp);
        const auto injected = 0.34f * (leftSigns[i] * diffuse[0] + rightSigns[i] * diffuse[1]);
        lines[i].push(injected + decay[i].next() * filtered);
        output[0] += leftSigns[i] * wet[i];
        output[1] += rightSigns[i] * wet[i];
    }
    const auto blend = mix.next();
    return { std::lerp(samples[0], output[0] * 0.31f, blend),
             std::lerp(samples[1], output[1] * 0.31f, blend) };
}
} // namespace cyfrin
