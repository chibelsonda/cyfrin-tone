#include "ui/components/analyzer/SignalAnalysisView.h"

namespace cyfrin::ui
{
SignalAnalysisView::SignalAnalysisView(SignalCapture& source) : capture(source) {}

SignalAnalysisView::~SignalAnalysisView()
{
    stopTimer();
    capture.setEnabled(false);
}

const SignalCapture::Frame& SignalAnalysisView::signal(Source source) const noexcept
{
    return frames[static_cast<std::size_t>(source)];
}

void SignalAnalysisView::visibilityChanged() { updateCapture(); }

void SignalAnalysisView::setCapturePaused(bool paused)
{
    capturePaused = paused;
    updateCapture();
}

void SignalAnalysisView::updateCapture()
{
    if (isVisible() && !capturePaused)
    {
        timerCallback();
        startTimerHz(24);
    }
    else
    {
        stopTimer();
        capture.setEnabled(false);
    }
}

void SignalAnalysisView::timerCallback()
{
    const auto showing = isShowing();
    capture.setEnabled(showing);
    const auto now = juce::Time::getMillisecondCounter();
    auto changed = false;
    for (std::size_t i = 0; i < frames.size(); ++i)
    {
        const auto source = static_cast<Source>(i);
        auto& frame = frames[i];
        if (showing && capture.readLatest(source, frame))
        {
            receivedAt[i] = now;
            signalChanged(source);
            changed = true;
        }
        else if (frame.size > 0 && (frame.session != capture.generation() || now - receivedAt[i] > 350))
        {
            frame.size = 0;
            signalChanged(source);
            changed = true;
        }
    }
    if (changed)
        repaint();
}
} // namespace cyfrin::ui
