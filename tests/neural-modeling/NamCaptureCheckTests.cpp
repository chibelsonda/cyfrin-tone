#include "TestSupport.h"
#include "core/serialization/Wave.h"
#include "features/neural-modeling/NamCaptureCheck.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace
{
using namespace cyfrin;
using cyfrin::test::expect;

/// Verify the reported issue without depending on the UI's wording or the ordering of checks.
bool hasIssue(const NamCaptureCheck& result, NamCaptureIssue issue)
{
    return std::ranges::find(result.issues, issue) != result.issues.end();
}

/// Exercise independent v3 markers with a delayed, polarity-inverted response and quiet DC offset.
void checkAlignmentAndLevels()
{
    constexpr std::size_t first = 504000, second = 552000, frames = 9120000;
    Wave excitation { 48000, std::vector<float>(frames), {} };
    Wave response { 48000, std::vector<float>(frames, 0.001f), {} };
    excitation.left[first] = excitation.left[second] = 0.5f;
    response.left[first + 347] = response.left[second + 348] = -0.25f;
    const auto valid = checkNamCapture(excitation, response);
    expect(valid.issues.empty() && valid.onsetOffset == 347, "Both response markers should support a positive delay");
    expect(valid.responsePeak == 0.25f && valid.nearFullScaleFrames == 0, "Peak should use absolute sample magnitude");

    response.left.back() = 1.0f;
    const auto clipped = checkNamCapture(excitation, response);
    expect(clipped.responsePeak == 1.0f && clipped.nearFullScaleFrames == 1 && hasIssue(clipped, NamCaptureIssue::nearFullScale),
           "Report full-scale samples even when timing is recoverable");

    response.left[first + 347] = response.left[second + 348] = response.left.back() = 0.001f;
    response.left[first - 34] = response.left[second - 34] = 0.2f;
    expect(checkNamCapture(excitation, response).onsetOffset == -34, "DAW overcompensation should show a negative delay");

    response.left[second - 34] = 0.001f;
    const auto missing = checkNamCapture(excitation, response);
    expect(!missing.onsetOffset && hasIssue(missing, NamCaptureIssue::responseMarkersMissing), "One marker cannot confirm alignment");
    response.left[second + 39] = 0.2f;
    const auto disagreement = checkNamCapture(excitation, response);
    expect(!disagreement.onsetOffset && hasIssue(disagreement, NamCaptureIssue::offsetsDisagree), "Reject different marker delays");

    excitation.left[second] = 0.0f;
    const auto wrongSource = checkNamCapture(excitation, response);
    expect(!wrongSource.onsetOffset && hasIssue(wrongSource, NamCaptureIssue::referenceMarkersMissing),
           "Do not infer timing from a reference without the expected markers");
}

/// Reject mismatched exports while still reporting the measured return level.
void checkFormats()
{
    const Wave excitation { 48000, { 0.1f, 0.0f }, {} };
    const Wave response { 44100, { 0.0f }, { 0.0f } };
    const auto result = checkNamCapture(excitation, response);
    expect(hasIssue(result, NamCaptureIssue::stereo) && hasIssue(result, NamCaptureIssue::wrongRate)
               && hasIssue(result, NamCaptureIssue::differentLengths) && hasIssue(result, NamCaptureIssue::silentResponse),
           "Report each independent problem in a mismatched silent WAV pair");
    expect(!result.onsetOffset, "A format mismatch should prevent alignment");
}

/// Detect an end-of-take shift even when the opening sync pulses agree.
void checkRepeatAlignment()
{
    constexpr std::size_t frames = 9120000, repeat = 432000, patternStart = 96000;
    constexpr std::size_t delay = 143, drift = 57;
    Wave source { 48000, std::vector<float>(frames), {} };
    Wave response { 48000, std::vector<float>(frames), {} };
    source.left[504000] = source.left[552000] = 0.5f;
    response.left[504000 + delay] = response.left[552000 + delay] = 0.25f;

    // Aperiodic repeated material makes the correlation peak unambiguous.
    std::uint32_t noise = 92;
    for (std::size_t i = patternStart; i < patternStart + 16000; ++i)
    {
        noise = 1664525u * noise + 1013904223u;
        const auto value = static_cast<float>(noise >> 16) / 65536.0f - 0.5f;
        source.left[i] = source.left[frames - repeat + i] = value;
        response.left[i + delay] = value * 0.6f;
        response.left[frames - repeat + i + delay + drift] = value * 0.4f;
    }
    const auto result = checkNamCapture(source, response);
    expect(result.onsetOffset == delay && result.repeatOffset == drift && hasIssue(result, NamCaptureIssue::repeatTimingChanged),
           "Report changed timing at the end even when the opening markers pass");
}

/// Own short WAV fixtures so the file API can be tested without distributing the upstream excitation.
struct TestFiles
{
    const std::filesystem::path excitation = "cyfrin-capture-test-excitation.wav", response = "cyfrin-capture-test-response.wav";

    ~TestFiles()
    {
        std::error_code error;
        std::filesystem::remove(excitation, error);
        std::filesystem::remove(response, error);
    }
};

/// Exercise the same bounded decoding and role-specific errors used by the Capture workspace.
void checkReadErrors()
{
    const TestFiles files;
    writeWave(files.excitation, { 48000, { 0.1f }, {} });
    writeWave(files.response, { 48000, { 0.2f }, {} });
    const auto result = checkNamCaptureFiles(files.excitation, files.response);
    expect(result.responsePeak == 0.2f && hasIssue(result, NamCaptureIssue::referenceMarkersMissing), "Read both WAVs through the file API");
    bool sameFileRejected = false;
    try { (void) checkNamCaptureFiles(files.excitation, files.excitation); }
    catch (const std::runtime_error&) { sameFileRejected = true; }
    expect(sameFileRejected, "Reject the excitation file selected in both fields");

    std::ofstream(files.response, std::ios::binary | std::ios::trunc) << "truncated";
    bool responseRejected = false;
    try { (void) checkNamCaptureFiles(files.excitation, files.response); }
    catch (const std::runtime_error& error) { responseRejected = std::string_view(error.what()).starts_with("Recorded response WAV"); }
    expect(responseRejected, "Identify which WAV is unreadable");
}
} // namespace

/** @brief Run synthetic regressions and optionally check a user-supplied standard v3 WAV pair. */
int main(int argc, char** argv)
{
    checkAlignmentAndLevels();
    checkFormats();
    checkRepeatAlignment();
    checkReadErrors();
    if (argc == 3)
    {
        const auto result = checkNamCaptureFiles(argv[1], argv[2]);
        expect(result.issues.empty() && result.onsetOffset.has_value(), "Expected a valid WAV pair with matching sync offsets");
        std::cout << "Sync offset " << *result.onsetOffset << " samples, peak " << result.responsePeak << '\n';
        if (result.repeatOffset)
            std::cout << "Closing passage shift " << *result.repeatOffset << " samples\n";
    }
}
