#include "features/neural-modeling/NamReampCheck.h"

#include "features/neural-modeling/NamCaptureCheck.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>

namespace cyfrin
{
namespace
{
constexpr std::size_t silenceFrames = namV3SampleRate / 2;
constexpr std::size_t phraseFrames = 3 * namV3SampleRate;
constexpr std::size_t probeFrames = phraseFrames + 2 * silenceFrames;
constexpr std::size_t openingFrames = 9 * namV3SampleRate;
constexpr float minimumRms = 0.0001f; // -80 dBFS RMS detection floor for the short check.

/// Measure sample RMS without removing the baseline or filtering the hardware return.
float rms(std::span<const float> audio)
{
    double sum = 0;
    for (const double sample : audio)
        sum += sample * sample;
    return static_cast<float>(std::sqrt(sum / static_cast<double>(audio.size())));
}
} // namespace

NamReampTake prepareNamReampCheck(const Wave& excitation)
{
    if (excitation.rate != namV3SampleRate || !excitation.right.empty() || excitation.left.size() < openingFrames)
        throw std::runtime_error("Choose a mono 48 kHz NAM v3 training WAV for the return check.");

    const auto opening = std::span(excitation.left).first(openingFrames);
    std::span<const float> excerpt;
    float strongest = 0.0f;
    // Use a strong guitar phrase instead of the v3 timing impulses or calibration noise.
    for (std::size_t start = 0; start + phraseFrames <= opening.size(); start += namV3SampleRate)
    {
        const auto candidate = opening.subspan(start, phraseFrames);
        if (const auto level = rms(candidate); level > strongest)
        {
            excerpt = candidate;
            strongest = level;
        }
    }
    if (strongest < minimumRms)
        throw std::runtime_error("The opening NAM v3 passage is too quiet for a return check.");

    NamReampTake take { { namV3SampleRate, std::vector<float>(probeFrames), {} },
                        { namV3SampleRate, std::vector<float>(probeFrames), {} } };
    constexpr std::size_t fadeFrames = namV3SampleRate / 100; // 10 ms to suppress clicks at the excerpt cuts.
    for (std::size_t i = 0; i < phraseFrames; ++i)
    {
        const auto edge = std::min({ i, phraseFrames - i - 1, fadeFrames });
        take.source.left[silenceFrames + i] = excerpt[i] * (static_cast<float>(edge) / static_cast<float>(fadeFrames));
    }
    return take;
}

NamReampCheck analyzeNamReampCheck(const Wave& response)
{
    if (response.rate != namV3SampleRate || !response.right.empty() || response.left.size() != probeFrames)
        throw std::runtime_error("The return check did not capture all four seconds.");

    float peak = 0.0f;
    for (const auto sample : response.left)
        peak = std::max(peak, std::abs(sample));
    const auto audio = std::span(response.left);
    constexpr std::size_t guard = namV3SampleRate / 8; // Ignore transitions within 125 ms of each boundary.
    const auto quiet = rms(audio.subspan(guard, silenceFrames - guard));
    const auto active = rms(audio.subspan(silenceFrames + guard, phraseFrames - 2 * guard));
    using Outcome = NamReampCheck::Outcome;
    const auto outcome = peak >= namCaptureNearFullScale ? Outcome::nearFullScale
        : active < minimumRms || active < 2.0f * quiet ? Outcome::lowReturn : Outcome::signal;
    return { outcome, peak, active, quiet };
}
} // namespace cyfrin
