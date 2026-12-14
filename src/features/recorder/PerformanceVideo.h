#pragma once

#include "features/recorder/TakeEdit.h"

#include <juce_core/juce_core.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace cyfrin
{
class CameraPreview;

struct VideoCamera
{
    juce::String name;
    juce::String device;
};

enum class CameraBackend { v4l2, avFoundation, directShow };
std::vector<VideoCamera> parseFfmpegCameras(CameraBackend backend, const juce::String& listing, bool audio = false);

enum class VideoAudio { processed, practiceMix };
enum class VideoLayout { original, landscape, portrait, square };

struct CameraMode
{
    int width = 0, height = 0, fps = 0;
    juce::String inputRate, format;
    bool codec = false;
    bool operator==(const CameraMode&) const = default;
};

struct VideoOptions
{
    juce::String camera;
    VideoAudio audio = VideoAudio::processed;
    std::shared_ptr<CameraPreview> preview;
    CameraMode mode;
    VideoLayout framing = VideoLayout::original;
    juce::String microphone;
    int processedLatencySamples = 0;
};

struct VideoSpan
{
    std::int64_t beginUs = 0, endUs = 0;
    int firstFrame = 0, frames = 0;
};

inline constexpr std::size_t maximumVideoSpans = 512;

struct VideoTimeline
{
    VideoAudio audio = VideoAudio::processed;
    int sampleRate = 0;
    std::int64_t frames = 0, originUs = 0;
    std::vector<VideoSpan> spans;
    int fps = 30;
    VideoLayout framing = VideoLayout::original;
    int microphoneBits = 0;
    int processedLatencySamples = 0;
};

struct ExportControl
{
    std::function<bool()> canceled;
    std::function<void(float)> progress;
};

struct VideoMixStem
{
    juce::File file;
    float levelDb = 0.0f;
    TakeTrack track = TakeTrack::backing;
};

struct VideoDelivery
{
    VideoLayout layout = VideoLayout::original;
    int resolution = 1080; // Short edge in pixels.
    int frameRate = 30;
    int quality = 20; // H.264 constant rate factor.
    int sampleRate = 48000;
    int audioBitrate = 192; // kbps
    TakeEdit edit;
    bool preferHardware = true;
};

juce::Result readVideoDeliverySettings(const juce::File& folder, VideoDelivery& settings);
juce::Result writeVideoDeliverySettings(const juce::File& folder, const VideoDelivery& settings);

std::vector<VideoCamera> availableVideoCameras(juce::String* diagnostic = nullptr);
std::vector<VideoCamera> availableCameraMicrophones(juce::String* diagnostic = nullptr);
std::vector<VideoCamera> parseAlsaCaptureDevices(const juce::String& listing);
std::vector<CameraMode> availableCameraModes(const juce::String& device);
std::vector<CameraMode> parseFfmpegCameraModes(CameraBackend backend, const juce::String& listing);
CameraMode preferredCameraMode(std::span<const CameraMode> modes);
std::int64_t videoTimeUs() noexcept;
juce::File performanceCameraSource(const juce::File& folder);
bool hasPerformanceVideoTimeline(const juce::File& folder);
juce::Result writePerformanceVideoTimeline(const juce::File& folder, VideoAudio audio,
                                            std::span<const VideoSpan> spans, std::int64_t originUs,
                                            int rate, std::int64_t frames, int fps = 30,
                                            VideoLayout framing = VideoLayout::original, int microphoneBits = 0,
                                            int processedLatencySamples = 0);
juce::Result readPerformanceVideoTimeline(const juce::File& folder, VideoTimeline& timeline);

// Runs on the Recorder writer. Capture timing is passed in the local monotonic clock.
class PerformanceVideo final
{
public:
    explicit PerformanceVideo(const juce::File& folder);
    ~PerformanceVideo();

    juce::Result start(const VideoOptions& options, const std::function<bool()>& opening);
    juce::Result stop(bool keepSource);
    bool recording();
    bool recordingMicrophone() const noexcept;
    juce::Result saveMicrophone(const juce::File& destination, std::span<const VideoSpan> spans, int rate, std::int64_t frames,
                                int bits, const ExportControl& control) const;
    juce::Result saveTimeline(VideoAudio audio, std::span<const VideoSpan> spans, int rate, std::int64_t frames,
                              int bits = 24) const;

private:
    struct Capture;
    std::unique_ptr<Capture> capture;
};

// Capture media has timestamps relative to originUs. WAV timestamps start at the first captured sample.
juce::Result exportPerformanceVideo(const juce::File& cameraMedia, const juce::File& audio,
                                    const juce::File& destination, std::span<const VideoSpan> spans,
                                    std::int64_t originUs, int rate, std::int64_t frames,
                                    const ExportControl& control = {}, int fps = 30,
                                    VideoLayout framing = VideoLayout::original, int processedLatencySamples = 0);
juce::Result replacePerformanceSoundtrack(const juce::File& video, const juce::File& audio,
                                          const juce::File& destination, int rate, std::int64_t frames,
                                          const ExportControl& control = {}, std::span<const VideoMixStem> stems = {},
                                          const TakeEdit& edit = {});
juce::Result exportVideoDelivery(const juce::File& source, const juce::File& destination, int rate, std::int64_t frames,
                                 const VideoDelivery& settings, const ExportControl& control = {});
juce::Result encodeTakeMp3(const juce::File& source, const juce::File& output,
                          const TakeEdit& edit, int rate, std::int64_t frames, const ExportControl& control);
juce::Result exportCameraMicrophone(const juce::File& source, const juce::File& destination,
                                    std::span<const VideoSpan> spans, std::int64_t originUs, int rate,
                                    std::int64_t frames, int bits, const ExportControl& control = {});
}
