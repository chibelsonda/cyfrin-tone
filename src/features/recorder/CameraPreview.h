#pragma once

#include "features/recorder/PerformanceVideo.h"

#include <juce_graphics/juce_graphics.h>

#include <memory>

namespace cyfrin
{
/// Decode bounded thumbnail frames across the saved take. May invoke media decoding off the message thread.
std::vector<juce::Image> makeTakeThumbnails(const juce::File& video, double duration,
                                            const std::function<bool()>& canceled = {});
inline constexpr int takePreviewFps = 12, takePreviewWidth = 160, takePreviewHeight = 90;
/// Decode a preview atlas for one second of a saved take at the requested starting second.
juce::Image decodeTakePreviewSecond(const juce::File& video, int startSecond,
                                    const std::function<bool()>& canceled = {});
inline constexpr int cameraPreviewPollMs = 16;

/// Owns the preview worker and coordinates exclusive webcam access with an active video take.
class CameraPreview final
{
public:
    /// Latest decoded preview frame or a diagnostic string. An invalid frame can represent an opening or failed camera.
    struct Snapshot
    {
        juce::Image frame;
        juce::String message;
    };

    CameraPreview();
    ~CameraPreview();

    // An empty device releases the idle camera. An active take continues independently.
    /// Request the default preview mode on the worker. An empty device closes the idle feed.
    void show(const juce::String& device);
    /// Request the given device and capture mode without waiting for a frame.
    void show(const juce::String& device, const CameraMode& mode);
    /// Query advertised modes for the device. This operation may open the device or invoke a platform media process.
    std::vector<CameraMode> findModes(const juce::String& device);
    /// Copy the latest preview state under the worker mutex for display.
    Snapshot snapshot() const;

private:
    friend class PerformanceVideo;
    /// Hand the camera from the idle worker to recording and return the recording JPEG destination. Called by the Recorder worker.
    juce::File beginCapture();
    /// Give the device back to the idle preview worker after capture ends.
    void endCapture();

    struct Worker;
    std::unique_ptr<Worker> worker;
};
} // namespace cyfrin
