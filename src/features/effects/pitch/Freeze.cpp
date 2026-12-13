#include "features/effects/pitch/Freeze.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr double turn = 2.0 * std::numbers::pi;
static_assert(std::atomic<Freeze::State>::is_always_lock_free);
}

void Freeze::prepare(double sampleRate)
{
    rate = sampleRate;
    prepareFrames(sampleRate);
    const auto count = inputBandCount();
    previous.resize(count);
    held.resize(count);
    energy.resize(count);
    peaks.reserve(count / 2);
    partials.reserve(count / 2);
    setSpeed(mix, 12.0f, sampleRate);
    attackStep = static_cast<float>(1.0 / (0.012 * rate));
    lastRelease = 0.0f;
    requested = false;
    configure(defaults(), true);
    reset();
}

void Freeze::reset() noexcept
{
    resetFrames();
    partials.clear();
    previousLevel = envelope = 0.0f;
    captureLead = 0;
    caught = false;
    status.store(requested ? State::waiting : State::ready, std::memory_order_relaxed);
}

void Freeze::configure(const Values& values, bool immediate) noexcept
{
    const auto hold = param(values, Param::freezeHold) >= 0.5f;
    if (hold != requested)
    {
        requested = hold;
        caught = false;
        captureLead = 0;
        previousLevel = 0.0f;
        status.store(hold ? State::waiting : State::ready, std::memory_order_relaxed);
    }
    const auto release = param(values, Param::freezeRelease);
    if (lastRelease != release)
    {
        lastRelease = release;
        releaseStep = static_cast<float>(1000.0 / (release * rate));
    }
    update(mix, param(values, Param::freezeMix) * 0.01f, immediate);
}

Stereo Freeze::process(Stereo input, float enabled) noexcept
{
    const auto wet = processFrame(input, requested && !caught).wet;
    if (captureLead > 0)
        --captureLead;
    const auto holding = requested && caught && captureLead == 0;
    envelope = holding ? std::min(1.0f, envelope + attackStep) : std::max(0.0f, envelope - releaseStep);
    if (!requested && envelope == 0.0f)
        partials.clear();
    const auto blend = mix.next() * envelope * enabled;
    return { std::lerp(input[0], wet[0], blend), std::lerp(input[1], wet[1], blend) };
}

bool Freeze::renderSpectrum(std::span<Band> frameBands) noexcept
{
    if (!caught && hasAnalysis())
    {
        const auto analysed = frameBands.first(previous.size());
        // Ignore converter noise or a silent rack. Two audible frames provide a usable phase difference.
        float level = 0.0f;
        for (const auto& band : analysed)
            level = std::max(level, std::norm(band.left) + std::norm(band.right));
        const auto halfTransform = static_cast<float>(outputBandCount());
        const auto threshold = (halfTransform * halfTransform) * 1.0e-8f;
        // Let the initial attack reach the center of the analysis window before taking its spectrum.
        if (requested && level > threshold && previousLevel > threshold && level <= previousLevel * 1.25f)
            capture(analysed);
        if (caught)
            previousLevel = 0.0f;
        else
        {
            std::ranges::copy(analysed, previous.begin());
            previousLevel = level;
        }
    }
    if (partials.empty())
        return false;

    std::ranges::fill(frameBands, Band {});
    auto first = std::size_t { 1 };
    for (auto& partial : partials)
    {
        const auto rotation = std::polar(1.0f, static_cast<float>(partial.phase));
        for (auto bin = first; bin < partial.end; ++bin)
            frameBands[bin] = { held[bin].left * rotation, held[bin].right * rotation };
        first = partial.end;
        // Accumulate phase in double precision without repeatedly scaling the held amplitudes.
        partial.phase = std::remainder(partial.phase + partial.advance, turn);
    }
    return true;
}

void Freeze::capture(std::span<const Band> frameBands) noexcept
{
    findPeaks(frameBands, energy, peaks);
    if (peaks.empty())
        return;
    std::ranges::copy(frameBands, held.begin());
    partials.clear();
    for (std::size_t i = 0; i < peaks.size(); ++i)
    {
        const auto peak = static_cast<std::size_t>(peaks[i]);
        const auto end = i + 1 < peaks.size() ? (peak + static_cast<std::size_t>(peaks[i + 1])) / 2 + 1 : energy.size() - 1;
        const auto expected = radiansPerBin() * static_cast<float>(peak);
        partials.push_back({ end, 0.0, phaseAdvance(frameBands[peak], previous[peak], expected) });
    }
    caught = true;
    captureLead = frameHop();
    status.store(State::holding, std::memory_order_relaxed);
}
} // namespace cyfrin
