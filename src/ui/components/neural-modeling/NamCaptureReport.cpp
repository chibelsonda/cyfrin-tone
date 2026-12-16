#include "ui/components/neural-modeling/NamCaptureReport.h"

#include "features/neural-modeling/NamCaptureCheck.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace cyfrin::ui
{
namespace
{
using juce::String;

/// Give each check a correction the user can apply to the WAV export or reamp.
String issueText(NamCaptureIssue issue, std::size_t fullScaleFrames)
{
    switch (issue)
    {
        case NamCaptureIssue::stereo: return "Use mono WAVs for both files.";
        case NamCaptureIssue::wrongRate: return "Use 48 kHz for both files.";
        case NamCaptureIssue::differentLengths: return "Export the response over the full training WAV timeline so both files have the same length.";
        case NamCaptureIssue::referenceMarkersMissing: return "Could not identify the v3 sync markers. Choose the original v3 training WAV from the NAM trainer.";
        case NamCaptureIssue::silentResponse: return "The response is silent or below -80 dBFS. Check the return routing and input level.";
        case NamCaptureIssue::nearFullScale: return String(static_cast<juce::int64>(fullScaleFrames))
            + " frames close to or above full scale. Check for clipping and re-record at a lower return level.";
        case NamCaptureIssue::responseMarkersMissing: return String::fromUTF8("Could not find both response markers within ±125 ms. Check the timeline alignment and whether the hardware passed the sync pulses.");
        case NamCaptureIssue::offsetsDisagree: return "The two sync offsets disagree. Check for timing edits, dropouts, or noise around the pulses.";
        case NamCaptureIssue::repeatCheckUncertain: return "Could not match the opening and closing validation passages reliably. Review the take in the NAM trainer.";
        case NamCaptureIssue::repeatTimingChanged: return "The closing passage shifted relative to the opening. Check for clock drift, dropouts, or edits.";
    }
    return {};
}

} // namespace

String describeNamCaptureCheck(const NamCaptureCheck& result)
{
    const auto peak = juce::Decibels::gainToDecibels(result.responsePeak, -120.0f);
    juce::StringArray lines { "Response peak  " + (peak > -120.0f ? String(peak, 1) : String::fromUTF8("−∞")) + " dBFS" };
    if (result.onsetOffset)
    {
        const auto offset = *result.onsetOffset;
        const auto sign = offset > 0 ? "+" : "";
        lines.add(String("Estimated sync offset  ") + sign + String(offset) + " samples (" + sign
                  + String(static_cast<double>(offset) / 48.0, 2) + " ms)");
    }
    if (result.repeatOffset)
        lines.add(String("Closing passage shift  ") + (*result.repeatOffset > 0 ? "+" : "") + String(*result.repeatOffset) + " samples");
    for (const auto issue : result.issues)
        lines.add(issueText(issue, result.nearFullScaleFrames));
    if (result.issues.empty())
        lines.add("Both sync markers agree.");
    return lines.joinIntoString("\n\n");
}

} // namespace cyfrin::ui
