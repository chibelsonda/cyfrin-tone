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

/// Platform-visible display label and the identifier passed to the capture backend.
struct VideoCamera
{
    juce::String name;
    juce::String device;
};

/// FFmpeg input backend whose enumeration format is being interpreted.
enum class CameraBackend { v4l2, avFoundation, directShow };
/// Extract selectable device names and identifiers from the requested FFmpeg backend's enumeration.
std::vector<VideoCamera> parseFfmpegCameras(CameraBackend backend, const juce::String& listing, bool audio = false);

/// Choose the recorded track used as the video's principal soundtrack.
enum class VideoAudio { processed, practiceMix };
/// Select the original picture geometry or a framed delivery aspect ratio.
enum class VideoLayout { original, landscape, portrait, square };

/// Advertised dimensions in pixels, frames per second, and backend-specific format tokens.
struct CameraMode
{
    int width = 0, height = 0, fps = 0;
    juce::String inputRate, format;
    bool codec = false;
    bool operator==(const CameraMode&) const = default;
};

/// Starting camera, mode, audio source, and preview choices for a Recorder take.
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

/// Maps a recorded interval on the monotonic camera clock (microseconds) to take sample frames.
struct VideoSpan
{
    std::int64_t beginUs = 0, endUs = 0;
    int firstFrame = 0, frames = 0;
};

inline constexpr std::size_t maximumVideoSpans = 512;

/// Versioned take timing that maps the capture clock to recorded PCM frames.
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

/// Cancellation and progress callbacks passed to offline media jobs.
struct ExportControl
{
    std::function<bool()> canceled;
    std::function<void(float)> progress;
};

/// One optional export stem and its relative gain in dB.
struct VideoMixStem
{
    juce::File file;
    float levelDb = 0.0f;
    TakeTrack track = TakeTrack::backing;
};

/// Delivery encoder settings with frame size in pixels, frame rate in FPS, and audio rate in Hz and bitrate in kbps.
struct VideoDelivery
{
    VideoLayout layout = VideoLayout::original;
    int resolution = 1080; // Short edge in pixels.
    int frameRate = 30;
    int quality = 20; // H.264 constant rate factor.
    int sampleRate = 48000;
    int audioBitrate = 192; // kbps
    TakeEdit edit;
    bool preferHardware = true; // Try available hardware encoders before falling back to software for a resized delivery.
};

/// Read validated delivery settings saved with the selected take.
juce::Result readVideoDeliverySettings(const juce::File& folder, VideoDelivery& settings);
/// Remember the settings of a delivery encode in the take directory.
juce::Result writeVideoDeliverySettings(const juce::File& folder, const VideoDelivery& settings);

/// Enumerate capture-capable cameras and optionally return a backend diagnostic. Call outside audio processing.
std::vector<VideoCamera> availableVideoCameras(juce::String* diagnostic = nullptr);
/// Enumerate supported camera microphone input identifiers.
std::vector<VideoCamera> availableCameraMicrophones(juce::String* diagnostic = nullptr);
/// Extract input identifiers from ALSA's capture device listing.
std::vector<VideoCamera> parseAlsaCaptureDevices(const juce::String& listing);
/// Query camera formats and rates offered by the current backend.
std::vector<CameraMode> availableCameraModes(const juce::String& device);
/// Interpret supported camera dimensions and rates from the selected backend's capability listing.
std::vector<CameraMode> parseFfmpegCameraModes(CameraBackend backend, const juce::String& listing);
/// Choose the preferred supported capture mode or return an empty mode for backend defaults.
CameraMode preferredCameraMode(std::span<const CameraMode> modes);
/// Return the local monotonic timestamp in microseconds used by Recorder's capture timeline.
std::int64_t videoTimeUs() noexcept;
/// Return the retained camera media path for the take.
juce::File performanceCameraSource(const juce::File& folder);
/// Check whether the take has a camera timeline sidecar.
bool hasPerformanceVideoTimeline(const juce::File& folder);
/// Persist the recorded spans and delivery metadata in the take directory.
juce::Result writePerformanceVideoTimeline(const juce::File& folder, VideoAudio audio,
                                            std::span<const VideoSpan> spans, std::int64_t originUs,
                                            int rate, std::int64_t frames, int fps = 30,
                                            VideoLayout framing = VideoLayout::original, int microphoneBits = 0,
                                            int processedLatencySamples = 0);
/// Load and validate the capture timeline for recovery or export.
juce::Result readPerformanceVideoTimeline(const juce::File& folder, VideoTimeline& timeline);

/// Owns the camera recording subprocess on the Recorder writer and maps capture to the local monotonic clock.
class PerformanceVideo final
{
public:
    explicit PerformanceVideo(const juce::File& folder);
    ~PerformanceVideo();

    /// Open the camera recording process after handing off the preview. Poll the opening callback for cancellation.
    juce::Result start(const VideoOptions& options, const std::function<bool()>& opening);
    /// Stop the capture process, optionally retain the media, and hand the camera back to preview.
    juce::Result stop(bool keepSource);
    /// Check whether the capture process is still running.
    bool recording();
    /// Report whether capture opened its optional microphone input.
    bool recordingMicrophone() const noexcept;
    /// Align and extract camera microphone audio to a WAV based on the recorded spans.
    juce::Result saveMicrophone(const juce::File& destination, std::span<const VideoSpan> spans, int rate, std::int64_t frames,
                                int bits, const ExportControl& control) const;
    /// Write the current capture timeline and soundtrack settings to the take folder.
    juce::Result saveTimeline(VideoAudio audio, std::span<const VideoSpan> spans, int rate, std::int64_t frames,
                              int bits = 24) const;

private:
    struct Capture;
    std::unique_ptr<Capture> capture;
};

// Capture media has timestamps relative to originUs. WAV timestamps start at the first captured sample.
/**
 * @brief Align the capture spans with the WAV and publish a video encode.
 * @param cameraMedia Recorded video with timestamps relative to the capture origin.
 * @param audio Source soundtrack with its first sample at time zero.
 * @param destination Final video path.
 * @param spans Capture intervals and corresponding WAV sample ranges.
 * @param originUs Capture clock origin in microseconds.
 * @param rate Audio sample rate in Hz.
 * @param frames Soundtrack length in sample frames.
 * @param control Offline cancellation and progress callbacks.
 * @param fps Requested output frame rate.
 * @param framing Output framing selection.
 * @param processedLatencySamples Starting rig delay in samples when using the processed soundtrack.
 */
juce::Result exportPerformanceVideo(const juce::File& cameraMedia, const juce::File& audio,
                                    const juce::File& destination, std::span<const VideoSpan> spans,
                                    std::int64_t originUs, int rate, std::int64_t frames,
                                    const ExportControl& control = {}, int fps = 30,
                                    VideoLayout framing = VideoLayout::original, int processedLatencySamples = 0);
/// Reuse the take picture when possible and export replacement audio with optional stem mixing and edits.
juce::Result replacePerformanceSoundtrack(const juce::File& video, const juce::File& audio,
                                          const juce::File& destination, int rate, std::int64_t frames,
                                          const ExportControl& control = {}, std::span<const VideoMixStem> stems = {},
                                          const TakeEdit& edit = {});
/// Encode the saved video with delivery timing, geometry, quality, and codec settings.
/// @note Run off the audio and message threads. Resized exports may retry hardware encoders and fall back to software.
juce::Result exportVideoDelivery(const juce::File& source, const juce::File& destination, int rate, std::int64_t frames,
                                 const VideoDelivery& settings, const ExportControl& control = {});
/// Encode the edited WAV content as an MP3 on an offline worker.
juce::Result encodeTakeMp3(const juce::File& source, const juce::File& output,
                          const TakeEdit& edit, int rate, std::int64_t frames, const ExportControl& control);
/// Extract and align the camera microphone track to the take's recorded sample ranges.
juce::Result exportCameraMicrophone(const juce::File& source, const juce::File& destination,
                                    std::span<const VideoSpan> spans, std::int64_t originUs, int rate,
                                    std::int64_t frames, int bits, const ExportControl& control = {});
}
