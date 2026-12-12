#pragma once

#include "features/practice/PracticeSession.h"

namespace cyfrin
{
inline constexpr auto practiceSessionExtension = ".cyfrinpractice";

juce::Result writePracticeSession(const juce::File& file, const PracticeSession::SessionSettings& settings);
juce::Result readPracticeSession(const juce::File& file, PracticeSession::SessionSettings& settings);
} // namespace cyfrin
