#pragma once

#include "features/analyzer/SignalCapture.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
class SignalAnalysisView : public juce::Component, private juce::Timer
{
public:
    explicit SignalAnalysisView(SignalCapture& capture);
    ~SignalAnalysisView() override;
    void visibilityChanged() final;

protected:
    using Source = SignalCapture::Source;
    const SignalCapture::Frame& signal(Source source) const noexcept;
    void setCapturePaused(bool paused);
    virtual void signalChanged(Source) {}

private:
    void updateCapture();
    void timerCallback() override;

    SignalCapture& capture;
    std::array<SignalCapture::Frame, 2> frames;
    std::array<juce::uint32, 2> receivedAt {};
    bool capturePaused = false;
};
} // namespace cyfrin::ui
