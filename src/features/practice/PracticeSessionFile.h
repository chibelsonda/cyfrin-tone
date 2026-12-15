#pragma once

#include "features/practice/PracticeSession.h"

namespace cyfrin
{
inline constexpr auto practiceSessionExtension = ".cyfrinpractice";

/// Serialize the saved track and practice settings to the chosen file.
juce::Result writePracticeSession(const juce::File& file, const PracticeSession::SessionSettings& settings);
/// Read and validate a saved practice session before updating the controls.
juce::Result readPracticeSession(const juce::File& file, PracticeSession::SessionSettings& settings);
} // namespace cyfrin
