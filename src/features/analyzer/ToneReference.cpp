#include "features/analyzer/ToneReference.h"

#include "core/serialization/Wave.h"

#include <signalsmith-linear/fft.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <numbers>
#include <numeric>
#include <span>
#include <stdexcept>
#include <vector>

namespace cyfrin
{
namespace
{
struct LevelWindow
{
    std::size_t centre;
    double power;
};

double powerDb(double power) noexcept { return 10.0 * std::log10(std::max(1.0e-12, power)); }

double percentileDb(std::span<const double> sortedPowers, double fraction)
{
    const auto position = static_cast<double>(sortedPowers.size() - 1) * fraction;
    const auto lower = static_cast<std::size_t>(position);
    const auto upper = std::min(lower + 1, sortedPowers.size() - 1);
    return std::lerp(powerDb(sortedPowers[lower]), powerDb(sortedPowers[upper]), position - static_cast<double>(lower));
}

std::vector<LevelWindow> analyzeLevels(std::span<const float> left, std::span<const float> right,
                                       ToneReferenceProfile& profile)
{
    const auto blockSize = profile.sampleRate / 50;
    std::vector<LevelWindow> windows;
    double sumLeft = 0, sumRight = 0, energyLeft = 0, energyRight = 0, cross = 0, peak = 0;
    for (std::size_t start = 0; start < left.size(); start += blockSize)
    {
        const auto length = std::min<std::size_t>(blockSize, left.size() - start);
        double blockPower = 0;
        for (std::size_t i = start; i < start + length; ++i)
        {
            const auto l = static_cast<double>(left[i]);
            const auto r = static_cast<double>(right.empty() ? left[i] : right[i]);
            const auto magnitude = std::max(std::abs(l), std::abs(r));
            if (!std::isfinite(l) || !std::isfinite(r) || magnitude > 32.0)
                throw std::runtime_error("Reference contains invalid samples");
            peak = std::max(peak, magnitude);
            profile.fullScaleFrames += magnitude >= 1.0;
            sumLeft += l;
            sumRight += r;
            energyLeft += l * l;
            energyRight += r * r;
            cross += l * r;
            blockPower += 0.5 * (l * l + r * r);
        }
        windows.push_back({ start + length / 2, blockPower / static_cast<double>(length) });
    }

    const auto frameCount = static_cast<double>(left.size());
    profile.peakDbfs = powerDb(peak * peak);
    profile.rmsDbfs = powerDb((energyLeft + energyRight) / (2.0 * frameCount));
    profile.crestDb = profile.peakDbfs - profile.rmsDbfs;
    if (profile.stereo)
    {
        const auto acLeft = std::max(0.0, energyLeft - sumLeft * sumLeft / frameCount);
        const auto acRight = std::max(0.0, energyRight - sumRight * sumRight / frameCount);
        const auto covariance = cross - sumLeft * sumRight / frameCount;
        const auto denominator = std::sqrt(acLeft * acRight);
        const auto sideEnergy = acLeft + acRight - 2.0 * covariance;
        profile.stereoCorrelation = denominator > 0.0 ? std::clamp(covariance / denominator, -1.0, 1.0) : 0.0;
        if (acLeft + acRight > 0.0)
            profile.sideEnergyFraction = std::clamp(sideEnergy / (2.0 * (acLeft + acRight)), 0.0, 1.0);
    }

    const auto strongest = std::ranges::max(windows, {}, &LevelWindow::power).power;
    const auto threshold = std::max(1.0e-10, strongest * 1.0e-4);
    std::erase_if(windows, [threshold](const auto& window) { return window.power < threshold; });
    if (windows.empty())
        throw std::runtime_error("Reference range is silent or below -100 dBFS RMS");

    std::vector<double> activePowers;
    activePowers.reserve(windows.size());
    for (const auto& window : windows)
        activePowers.push_back(window.power);
    std::ranges::sort(activePowers);
    profile.dynamicSpreadDb = percentileDb(activePowers, 0.9) - percentileDb(activePowers, 0.1);
    return windows;
}

void analyzeSpectrum(std::span<const float> left, std::span<const float> right, std::span<const LevelWindow> active,
                     ToneReferenceProfile& profile)
{
    constexpr std::size_t maxWindows = 96;
    constexpr auto turn = 2.0 * std::numbers::pi_v<double>;
    using Complex = std::complex<float>;
    const auto fftSize = std::bit_ceil(static_cast<std::size_t>(profile.sampleRate / 12));
    const auto length = std::min(fftSize, left.size());
    const auto binWidth = static_cast<double>(profile.sampleRate) / static_cast<double>(fftSize);
    signalsmith::linear::FFT<float> transform(fftSize);
    std::vector<Complex> time(fftSize), spectrum(fftSize);
    std::vector<double> powers(fftSize / 2 + 1), windowPowers(powers.size());
    std::vector<float> hann(length);
    for (std::size_t i = 0; i < length; ++i)
        hann[i] = static_cast<float>(0.5 - 0.5 * std::cos(turn * (static_cast<double>(i) + 0.5) / static_cast<double>(length)));

    const auto calculate = [&](std::span<const float> section)
    {
        const auto mean = std::accumulate(section.begin(), section.end(), 0.0) / static_cast<double>(section.size());
        for (std::size_t i = 0; i < length; ++i)
            time[i] = static_cast<float>(static_cast<double>(section[i]) - mean) * hann[i];
        transform.fft(time.data(), spectrum.data());
        for (std::size_t i = 0; i < windowPowers.size(); ++i)
            windowPowers[i] += static_cast<double>(std::norm(spectrum[i]));
    };

    const auto windows = std::min(maxWindows, active.size());
    const auto steps = std::max<std::size_t>(1, windows - 1);
    auto previous = left.size();
    for (std::size_t i = 0; i < windows; ++i)
    {
        const auto centre = active[i * (active.size() - 1) / steps].centre;
        const auto start = std::min(centre > length / 2 ? centre - length / 2 : 0, left.size() - length);
        if (start == previous)
            continue;
        previous = start;
        std::ranges::fill(windowPowers, 0.0);
        calculate(left.subspan(start, length));
        if (!right.empty())
            calculate(right.subspan(start, length));
        for (std::size_t bin = 1; bin < powers.size(); ++bin)
            powers[bin] += windowPowers[bin];
        // Short excerpts still get a spectrum, but need several cycles for overtone measurement.
        if (length >= profile.sampleRate / 16)
        {
            const auto audibleBins = static_cast<std::size_t>(std::ceil(20000.0 / binWidth));
            profile.harmonics.observe(std::span(windowPowers).first(std::min(audibleBins, windowPowers.size())), binWidth);
        }
    }

    const auto& edges = ToneReferenceProfile::bandEdgesHz;
    double total = 0, weightedHz = 0, strongest = 0;
    for (std::size_t bin = 1; bin < powers.size(); ++bin)
    {
        const auto hertz = static_cast<double>(bin) * binWidth;
        const auto upper = std::ranges::upper_bound(edges, hertz);
        if (upper == edges.begin() || upper == edges.end())
            continue;
        const auto power = bin + 1 == powers.size() ? 0.5 * powers[bin] : powers[bin];
        const auto band = static_cast<std::size_t>(upper - edges.begin() - 1);
        profile.bandEnergyFractions[band] += power;
        total += power;
        weightedHz += hertz * power;
        if (power > strongest)
        {
            strongest = power;
            profile.strongestHz = hertz;
        }
    }
    if (total <= 0.0)
        throw std::runtime_error("Reference range has no measurable energy from 20 Hz to 20 kHz");

    profile.centroidHz = weightedHz / total;
    for (auto& fraction : profile.bandEnergyFractions)
        fraction /= total;
}
} // namespace

Wave readToneReferenceWave(const std::filesystem::path& file)
{
    return readWave(file, 64u * 1024u * 1024u, 128u * 1024u * 1024u);
}

ToneReferenceProfile analyzeToneReference(const Wave& audio)
{
    const auto duration = static_cast<double>(audio.left.size()) / std::max(1u, audio.rate);
    return analyzeToneReferenceRange(audio, 0.0, duration);
}

ToneReferenceProfile analyzeToneReferenceRange(const Wave& audio, double startSeconds, double endSeconds)
{
    if (audio.rate < 22050 || audio.rate > 192000 || audio.left.empty()
        || (!audio.right.empty() && audio.right.size() != audio.left.size()))
        throw std::runtime_error("Expected mono or stereo reference audio from 22.05 to 192 kHz");
    const auto duration = static_cast<double>(audio.left.size()) / audio.rate;
    if (!std::isfinite(startSeconds) || !std::isfinite(endSeconds) || startSeconds < 0.0
        || endSeconds <= startSeconds || endSeconds > duration)
        throw std::runtime_error("Select a reference range within the audio duration");

    const auto first = static_cast<std::size_t>(std::llround(startSeconds * audio.rate));
    const auto last = static_cast<std::size_t>(std::llround(endSeconds * audio.rate));
    const auto frames = last - first;
    if (frames == 0 || frames > static_cast<std::size_t>(audio.rate) * ToneReferenceProfile::maxDurationSeconds)
        throw std::runtime_error("Select a nonempty reference range of up to 60 seconds with --range START END");

    const auto left = std::span(audio.left).subspan(first, frames);
    const auto right = audio.right.empty() ? std::span<const float> {} : std::span(audio.right).subspan(first, frames);
    ToneReferenceProfile profile { audio.rate, !right.empty(), first, frames };
    const auto active = analyzeLevels(left, right, profile);
    analyzeSpectrum(left, right, active, profile);
    return profile;
}
} // namespace cyfrin
