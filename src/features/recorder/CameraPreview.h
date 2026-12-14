#pragma once

#include "features/recorder/PerformanceVideo.h"

#include <juce_graphics/juce_graphics.h>

#include <memory>

namespace cyfrin
{
std::vector<juce::Image> makeTakeThumbnails(const juce::File& video, double duration,
                                            const std::function<bool()>& canceled = {});
inline constexpr int takePreviewFps = 12, takePreviewWidth = 160, takePreviewHeight = 90;
juce::Image decodeTakePreviewSecond(const juce::File& video, int startSecond,
                                    const std::function<bool()>& canceled = {});
inline constexpr int cameraPreviewPollMs = 16;

class CameraPreview final
{
public:
    struct Snapshot
    {
        juce::Image frame;
        juce::String message;
    };

    CameraPreview();
    ~CameraPreview();

    // An empty device releases the idle camera. An active take continues independently.
    void show(const juce::String& device);
    void show(const juce::String& device, const CameraMode& mode);
    std::vector<CameraMode> findModes(const juce::String& device);
    Snapshot snapshot() const;

private:
    friend class PerformanceVideo;
    juce::File beginCapture();
    void endCapture();

    struct Worker;
    std::unique_ptr<Worker> worker;
};
} // namespace cyfrin
