#include "features/neural-modeling/NamCaptureCheck.h"

#include "core/serialization/Wave.h"
#include "features/neural-modeling/NamCaptureAlignment.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <stdexcept>
#include <string>

namespace cyfrin
{
namespace
{
// NAM v3 places two sync pulses in the quiet interval after the first validation passage.
constexpr std::array<std::size_t, 2> markerPositions { 504000, 552000 };
constexpr std::size_t trainingFrames = 190 * namV3SampleRate;
constexpr auto searchHalfWidth = namV3SampleRate / 8; // ±125 ms, inside the quiet interval around each pulse.
constexpr float nearFullScale = 0.999f;
constexpr float minimumSignal = 0.0001f; // −80 dBFS.
constexpr int markerTolerance = 8; // Less than 0.17 ms at 48 kHz.

/// Measure the quiet lead-in and find the first clear excursion around one known sync pulse.
std::optional<int> markerOnset(std::span<const float> audio, std::size_t centre, unsigned search)
{
    const auto leadIn = audio.subspan(centre - 2 * search, search);
    double sum = 0.0, squares = 0.0;
    for (const double sample : leadIn)
    {
        sum += sample;
        squares += sample * sample;
    }
    const auto count = static_cast<double>(leadIn.size());
    const auto mean = sum / count;
    const auto noise = std::sqrt(std::max(0.0, squares / count - mean * mean));
    const auto vicinity = audio.subspan(centre - search, 2 * search + 1);
    double peak = 0.0;
    for (const auto sample : vicinity)
        peak = std::max(peak, std::abs(sample - mean));
    if (peak < std::max<double>(minimumSignal, 12.0 * noise))
        return std::nullopt;

    // A noise-relative floor ignores the lead-in. A peak-relative floor avoids treating very quiet ringing as onset.
    const auto threshold = std::max<double>({ minimumSignal, 8.0 * noise, peak * 0.01 });
    const auto onset = std::ranges::find_if(vicinity, [mean, threshold](float sample)
    {
        return std::abs(sample - mean) >= threshold;
    });
    return static_cast<int>(onset - vicinity.begin()) - static_cast<int>(search);
}

/// Confirm the v3 timeline and recover the original pulse onsets for offset calculations.
std::optional<std::array<int, markerPositions.size()>> referenceOnsets(const Wave& source)
{
    if (source.rate != namV3SampleRate || !source.right.empty() || source.left.size() != trainingFrames)
        return std::nullopt;

    std::array<int, markerPositions.size()> onsets {};
    for (std::size_t i = 0; i < markerPositions.size(); ++i)
    {
        const auto offset = markerOnset(source.left, markerPositions[i], searchHalfWidth);
        if (!offset || std::abs(*offset) > markerTolerance)
            return std::nullopt;
        onsets[i] = *offset;
    }
    return onsets;
}

/// Read one WAV with limits sufficient for the standard training signal and a stereo export mistake.
Wave readCaptureWave(const std::filesystem::path& path, const char* role)
{
    try
    {
        constexpr std::size_t maxBytes = 128 * 1024 * 1024;
        return readWave(path, trainingFrames * 2, maxBytes);
    }
    catch (const std::runtime_error& error)
    {
        throw std::runtime_error(std::string(role) + " WAV. " + error.what());
    }
}
} // namespace

NamCaptureCheck checkNamCapture(const Wave& excitation, const Wave& response)
{
    NamCaptureCheck result;
    auto& issues = result.issues;
    if (!excitation.right.empty() || !response.right.empty())
        issues.push_back(NamCaptureIssue::stereo);
    if (excitation.rate != namV3SampleRate || response.rate != namV3SampleRate)
        issues.push_back(NamCaptureIssue::wrongRate);
    if (excitation.left.size() != response.left.size())
        issues.push_back(NamCaptureIssue::differentLengths);
    const auto canAlign = issues.empty();

    for (std::size_t i = 0; i < response.left.size(); ++i)
    {
        const auto right = i < response.right.size() ? std::abs(response.right[i]) : 0.0f;
        const auto peak = std::max(std::abs(response.left[i]), right);
        result.responsePeak = std::max(result.responsePeak, peak);
        result.nearFullScaleFrames += peak >= nearFullScale ? 1u : 0u;
    }
    if (result.nearFullScaleFrames != 0)
        issues.push_back(NamCaptureIssue::nearFullScale);
    if (result.responsePeak < minimumSignal)
        issues.push_back(NamCaptureIssue::silentResponse);
    if (!canAlign)
        return result;

    const auto sourceOnsets = referenceOnsets(excitation);
    if (!sourceOnsets)
        issues.push_back(NamCaptureIssue::referenceMarkersMissing);
    else if (result.responsePeak >= minimumSignal)
    {
        const auto firstOnset = markerOnset(response.left, markerPositions[0], searchHalfWidth);
        const auto secondOnset = markerOnset(response.left, markerPositions[1], searchHalfWidth);
        if (!firstOnset || !secondOnset)
            issues.push_back(NamCaptureIssue::responseMarkersMissing);
        else
        {
            const auto first = *firstOnset - (*sourceOnsets)[0];
            const auto second = *secondOnset - (*sourceOnsets)[1];
            if (std::abs(first - second) > markerTolerance)
                issues.push_back(NamCaptureIssue::offsetsDisagree);
            else
            {
                result.onsetOffset = std::min(first, second);
                const auto repeat = measureNamValidationRepeat(excitation.left, response.left, *result.onsetOffset);
                result.repeatOffset = repeat.offset;
                if (repeat.referenceRepeats && !repeat.offset)
                    issues.push_back(NamCaptureIssue::repeatCheckUncertain);
                else if (repeat.offset && std::abs(*repeat.offset) > markerTolerance)
                    issues.push_back(NamCaptureIssue::repeatTimingChanged);
            }
        }
    }
    return result;
}

NamCaptureCheck checkNamCaptureFiles(const std::filesystem::path& excitation, const std::filesystem::path& response)
{
    std::error_code error;
    if (excitation == response || std::filesystem::equivalent(excitation, response, error))
        throw std::runtime_error("Choose separate files for the training signal and recorded response.");
    const auto source = readCaptureWave(excitation, "Training signal");
    return checkNamCapture(source, readNamResponseWave(response));
}

Wave readNamTrainingWave(const std::filesystem::path& path)
{
    auto source = readCaptureWave(path, "Training signal");
    if (!referenceOnsets(source))
        throw std::runtime_error("Choose the original mono 48 kHz NAM v3 training WAV with both sync pulses.");
    if (std::ranges::any_of(source.left, [](float sample) { return std::abs(sample) > 1.0f; }))
        throw std::runtime_error("The training WAV contains samples above full scale.");
    return source;
}

Wave readNamResponseWave(const std::filesystem::path& path)
{
    return readCaptureWave(path, "Recorded response");
}
} // namespace cyfrin
