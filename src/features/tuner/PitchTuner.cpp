#include "features/tuner/PitchTuner.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace cyfrin
{
namespace
{
constexpr double minimumFrequency = 28.0, maximumFrequency = 1500.0;
constexpr double maximumAnalysisRate = 12000.0;
constexpr auto largestLag = static_cast<int>(maximumAnalysisRate / minimumFrequency) + 3;

float detectPitch(std::span<const float> samples, double rate) noexcept
{
    // Check the newer half of the window so the reading clears as the string falls silent.
    const auto recent = samples.last(samples.size() / 2);
    double sum = 0.0, energy = 0.0;
    for (const auto sample : recent)
    {
        sum += sample;
        energy += sample * sample;
    }
    constexpr double minimumRms = 0.0005;
    const auto count = static_cast<double>(recent.size());
    if (energy - sum * sum / count < count * minimumRms * minimumRms)
        return 0.0f;

    // Measure the mismatch at each lag and normalize it by the mean of the shorter lags.
    const auto firstLag = static_cast<int>(rate / maximumFrequency);
    const auto lastLag = static_cast<int>(std::ceil(rate / minimumFrequency)) + 1;
    const auto comparisons = samples.size() - static_cast<std::size_t>(lastLag);
    std::array<double, largestLag + 1> errors {};
    std::array<double, largestLag + 1> difference {};
    difference[0] = 1.0;
    double total = 0.0;
    for (int lag = 1; lag <= lastLag; ++lag)
    {
        const auto* shifted = samples.data() + lag;
        double error = 0.0;
        for (std::size_t i = 0; i < comparisons; ++i)
        {
            const auto delta = samples[i] - shifted[i];
            error += delta * delta;
        }
        total += error;
        const auto index = static_cast<std::size_t>(lag);
        errors[index] = error;
        difference[index] = total > 0.0 ? error * lag / total : 1.0;
    }

    struct PeriodFit { double samples, mismatch; };
    const auto interpolate = [&errors, &difference](std::size_t lag) -> PeriodFit
    {
        const auto before = errors[lag - 1], centre = errors[lag], after = errors[lag + 1];
        const auto curvature = before - 2.0 * centre + after;
        const auto correction = curvature > 0.0 ? std::clamp(0.5 * (before - after) / curvature, -0.5, 0.5) : 0.0;
        const auto residual = std::max(0.0, centre + 0.5 * correction * (after - before + correction * curvature));
        return { static_cast<double>(lag) + correction, centre > 0.0 ? difference[lag] * residual / centre : 0.0 };
    };
    constexpr double maximumMismatch = 0.15;
    for (auto lag = static_cast<std::size_t>(firstLag); lag < static_cast<std::size_t>(lastLag); ++lag)
    {
        const auto before = difference[lag - 1];
        const auto centre = difference[lag];
        const auto after = difference[lag + 1];
        if (centre >= maximumMismatch || centre > before || centre >= after)
            continue;

        auto fit = interpolate(lag);
        const auto twice = std::lround(2.0 * fit.samples);
        // A strong second harmonic can match half a period. Compare fitted errors
        // only where the shorter period has enough samples for a reliable fit.
        constexpr std::size_t minimumOctaveLag = 12;
        if (lag >= minimumOctaveLag && twice + 2 < lastLag)
        {
            const auto nearby = std::min_element(errors.begin() + twice - 2, errors.begin() + twice + 3);
            const auto longer = interpolate(static_cast<std::size_t>(nearby - errors.begin()));
            if (fit.mismatch - longer.mismatch > 0.02 && longer.mismatch < 0.5 * fit.mismatch)
                fit = longer;
        }

        auto period = fit.samples;
        if (period < 32.0)
        {
            // Compare four periods to reduce interpolation error on high notes.
            constexpr int periods = 4;
            const auto target = std::lround(period * periods);
            const auto nearby = std::min_element(errors.begin() + target - 2, errors.begin() + target + 3);
            period = interpolate(static_cast<std::size_t>(nearby - errors.begin())).samples / periods;
        }
        const auto frequency = rate / period;
        if (frequency >= minimumFrequency && frequency <= maximumFrequency)
            return static_cast<float>(frequency);
    }
    return 0.0f;
}
} // namespace

PitchTuner::PitchTuner() : Thread("Cyfrin Tone pitch analysis") {}
PitchTuner::~PitchTuner() { release(); }

void PitchTuner::prepare(double rate)
{
    release();
    if (!std::isfinite(rate) || rate < 8000.0 || rate > 192000.0)
        return;

    decimation = static_cast<int>(std::ceil(rate / maximumAnalysisRate));
    analysisRate = rate / decimation;
    hopSize = static_cast<int>(std::lround(analysisRate * 0.035));
    constexpr double cutoff = 2400.0;
    filterCoefficient = static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * cutoff / rate));
    queue.reset();
    producerSession = 0;
    prepared.store(startThread(), std::memory_order_release);
}

void PitchTuner::release()
{
    prepared.store(false, std::memory_order_release);
    stopThread(-1);
    result.store(Result {}, std::memory_order_relaxed);
}

void PitchTuner::addReader() noexcept
{
    if (++readers == 1)
        changeSession();
}

void PitchTuner::removeReader() noexcept
{
    jassert(readers > 0);
    if (--readers == 0)
        changeSession();
}

void PitchTuner::changeSession() noexcept
{
    session.fetch_add(1, std::memory_order_relaxed);
    notify();
}

std::optional<PitchTuner::Note> PitchTuner::note() const noexcept
{
    const auto current = session.load(std::memory_order_relaxed);
    const auto reading = result.load(std::memory_order_relaxed);
    if (!isPrepared() || (current & 1u) == 0 || reading.session != current || reading.hertz <= 0.0f)
        return {};

    const auto pitch = 69.0 + 12.0 * std::log2(reading.hertz / referenceAHz);
    const auto midiNote = static_cast<int>(std::lround(pitch));
    return Note { midiNote, reading.hertz, static_cast<float>((pitch - midiNote) * 100.0) };
}

void PitchTuner::push(const float* samples, int frames) noexcept
{
    const auto current = session.load(std::memory_order_relaxed);
    if ((current & 1u) == 0 || !isPrepared())
        return;
    if (producerSession != current)
    {
        producerSession = current;
        writeIndex = decimationPhase = 0;
        framesUntilAnalysis = windowSize;
        firstPole = secondPole = 0.0f;
    }
    for (int i = 0; i < frames; ++i)
    {
        const auto sample = std::isfinite(samples[i]) ? std::clamp(samples[i], -1.0f, 1.0f) : 0.0f;
        firstPole += filterCoefficient * (sample - firstPole);
        secondPole += filterCoefficient * (firstPole - secondPole);
        if (++decimationPhase < decimation)
            continue;
        decimationPhase = 0;
        history[static_cast<std::size_t>(writeIndex)] = secondPole;
        writeIndex = (writeIndex + 1) % windowSize;
        if (--framesUntilAnalysis == 0)
        {
            enqueue(current);
            framesUntilAnalysis = hopSize;
        }
    }
}

void PitchTuner::enqueue(unsigned current) noexcept
{
    const auto slot = queue.write(1);
    if (slot.blockSize1 == 0)
        return;
    auto& frame = pending[static_cast<std::size_t>(slot.startIndex1)];
    const auto begin = history.begin() + writeIndex;
    const auto output = std::copy(begin, history.end(), frame.samples.begin());
    std::copy(history.begin(), begin, output);
    frame.session = current;
}

void PitchTuner::run()
{
    auto lastFrameTime = juce::Time::getMillisecondCounter();
    while (!threadShouldExit())
    {
        Frame frame {};
        {
            const auto slots = queue.read(queue.getNumReady());
            const auto last = slots.blockSize2 > 0 ? slots.startIndex2 + slots.blockSize2 - 1
                                                   : slots.startIndex1 + slots.blockSize1 - 1;
            if (slots.blockSize1 > 0)
                frame = pending[static_cast<std::size_t>(last)];
        }
        const auto current = session.load(std::memory_order_relaxed);
        const auto now = juce::Time::getMillisecondCounter();
        if ((current & 1u) != 0 && frame.session == current)
        {
            result.store({ current, detectPitch(frame.samples, analysisRate) }, std::memory_order_relaxed);
            lastFrameTime = now;
        }
        else if (now - lastFrameTime > 300)
        {
            result.store(Result {}, std::memory_order_relaxed);
        }
        wait((current & 1u) != 0 ? 10 : -1);
    }
}
} // namespace cyfrin
