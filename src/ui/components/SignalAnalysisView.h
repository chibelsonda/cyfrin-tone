#pragma once

#include "features/analyzer/SignalCapture.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
/// Base view that consumes published analysis frames on a message-thread timer.
class SignalAnalysisView : public juce::Component, private juce::Timer
{
public:
    explicit SignalAnalysisView(SignalCapture& capture);
    ~SignalAnalysisView() override;
    void visibilityChanged() final;

protected:
    using Source = SignalCapture::Source;
    const SignalCapture::Frame& signal(Source source) const noexcept;
    /// Control acquisition while keeping the current display data available.
    void setCapturePaused(bool paused);
    virtual void signalChanged(Source) {}

private:
    /// Update frame acquisition to match the view's visibility and pause state.
    void updateCapture();
    void timerCallback() override;

    SignalCapture& capture;
    std::array<SignalCapture::Frame, 2> frames;
    std::array<juce::uint32, 2> receivedAt {};
    bool capturePaused = false;
};
} // namespace cyfrin::ui
