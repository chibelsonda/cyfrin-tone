#include "features/recorder/PerformanceVideo.h"
#include "features/recorder/CameraPreview.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#elif JUCE_LINUX || JUCE_MAC
 #include <cerrno>
 #include <csignal>
 #include <fcntl.h>
 #include <spawn.h>
 #include <sys/wait.h>
 #include <unistd.h>
 #if JUCE_MAC
  #include <crt_externs.h>
 #else
extern char** environ;
 #endif
#endif
#if JUCE_LINUX
 #include <linux/videodev2.h>
 #include <sys/ioctl.h>
#endif

namespace cyfrin
{
using namespace std::chrono;
using juce::File;
using juce::Result;
using juce::String;

std::int64_t videoTimeUs() noexcept
{
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

namespace
{
File timelineFile(const File& folder) { return folder.getChildFile("Video Timeline.json"); }
File deliveryFile(const File& folder) { return folder.getChildFile("Video Export.json"); }

bool validTimeline(std::span<const VideoSpan> spans, std::int64_t originUs, int rate, std::int64_t frames)
{
    if (originUs < 0 || rate < 8000 || rate > 192000 || frames <= 0 || spans.empty() || spans.size() > maximumVideoSpans)
        return false;

    std::int64_t written = 0;
    auto previousEnd = originUs;
    for (const auto& span : spans)
    {
        if (span.beginUs < previousEnd || span.endUs <= span.beginUs || span.frames <= 0 || span.firstFrame != written)
            return false;
        previousEnd = span.endUs;
        written += span.frames;
    }
    return written == frames;
}

bool integer(const juce::var& value) { return value.isInt() || value.isInt64(); }

bool deliveryFrameRate(int fps) { return fps == 24 || fps == 30 || fps == 60; }
bool microphoneBitDepth(int bits) { return bits == 16 || bits == 24 || bits == 32; }

bool validFraming(VideoLayout layout) { return layout >= VideoLayout::original && layout <= VideoLayout::square; }

bool validDeliveryFormat(const VideoDelivery& settings)
{
    return validFraming(settings.layout) && settings.layout != VideoLayout::original
        && (settings.resolution == 720 || settings.resolution == 1080 || settings.resolution == 1440 || settings.resolution == 2160)
        && deliveryFrameRate(settings.frameRate) && settings.quality >= 12 && settings.quality <= 32
        && (settings.sampleRate == 44100 || settings.sampleRate == 48000 || settings.sampleRate == 96000)
        && settings.audioBitrate >= 96 && settings.audioBitrate <= 320;
}

bool cameraDimensions(int width, int height)
{
    return width > 0 && width <= 3840 && height >= 720 && height <= 2160 && width % 2 == 0 && height % 2 == 0;
}

void addCameraMode(std::vector<CameraMode>& modes, CameraMode mode)
{
    if (!cameraDimensions(mode.width, mode.height) || !deliveryFrameRate(mode.fps))
        return;
    const auto duplicate = std::find_if(modes.begin(), modes.end(), [&](const auto& existing)
    {
        return existing.width == mode.width && existing.height == mode.height && existing.fps == mode.fps;
    });
    if (duplicate == modes.end())
        modes.push_back(std::move(mode));
    else if (mode.codec && !duplicate->codec)
        *duplicate = std::move(mode);
}

void addModeRange(std::vector<CameraMode>& modes, int width, int height, double minimum, double maximum,
                  const String& format = {}, bool codec = false)
{
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum <= 0.0 || maximum < minimum)
        return;
    for (const auto fps : { 24, 30, 60 })
    {
        if (fps >= minimum - 0.075 && fps <= maximum + 0.075)
        {
            const auto native = std::clamp(static_cast<double>(fps), minimum, maximum);
            const auto rate = native == fps ? String(fps) : String(native, 6);
            addCameraMode(modes, { width, height, fps, rate, format, codec });
        }
    }
}
}

std::vector<CameraMode> parseFfmpegCameraModes(CameraBackend backend, const String& listing)
{
    std::vector<CameraMode> modes;
    const auto dimension = [](const String& value)
    {
        const auto width = value.upToFirstOccurrenceOf("x", false, false);
        const auto height = value.fromFirstOccurrenceOf("x", false, false);
        return std::pair { width.getIntValue(), height.getIntValue() };
    };
    bool supported = false;
    for (const auto& line : juce::StringArray::fromLines(listing))
    {
        if (backend == CameraBackend::avFoundation)
        {
            if (line.containsIgnoreCase("Supported modes:"))
                supported = true;
            const auto entry = line.fromFirstOccurrenceOf("] ", false, false).trim();
            const auto at = entry.indexOf("@[");
            if (supported && at >= 0)
            {
                const auto [width, height] = dimension(entry.substring(0, at));
                const auto tokens = juce::StringArray::fromTokens(entry.substring(at + 2).upToFirstOccurrenceOf("]", false, false),
                                                                   " \t", {});
                if (tokens.size() == 2)
                    addModeRange(modes, width, height, tokens[0].getDoubleValue(), tokens[1].getDoubleValue());
            }
        }
        else if (backend == CameraBackend::directShow && line.contains(" min s=") && line.contains(" max s="))
        {
            const auto range = line.fromFirstOccurrenceOf(" min s=", false, false);
            const auto low = range.upToFirstOccurrenceOf(" max s=", false, false);
            const auto high = range.fromFirstOccurrenceOf(" max s=", false, false);
            const auto dimensions = low.upToFirstOccurrenceOf(" fps=", false, false);
            // A dimension range does not expose the driver's dimension increment. Only offer fixed modes.
            if (dimensions != high.upToFirstOccurrenceOf(" fps=", false, false))
                continue;
            const auto [width, height] = dimension(dimensions);
            const auto codec = line.contains(" vcodec=");
            const auto format = line.fromFirstOccurrenceOf(codec ? " vcodec=" : " pixel_format=", false, false)
                .upToFirstOccurrenceOf(" ", false, false);
            if (format.isNotEmpty() && format.containsOnly("abcdefghijklmnopqrstuvwxyz0123456789_"))
                addModeRange(modes, width, height, low.fromFirstOccurrenceOf(" fps=", false, false).getDoubleValue(),
                             high.fromFirstOccurrenceOf(" fps=", false, false).getDoubleValue(), format, codec);
        }
    }
    return modes;
}

CameraMode preferredCameraMode(std::span<const CameraMode> modes)
{
    for (const auto width : { 1920, 1280 })
    {
        const auto match = std::ranges::find_if(modes, [width](const auto& mode)
        {
            return mode.width == width && mode.height == width * 9 / 16 && mode.fps == 30;
        });
        if (match != modes.end())
            return *match;
    }
    return {};
}

File performanceCameraSource(const File& folder) { return folder.getChildFile("Camera Source.mkv"); }

bool hasPerformanceVideoTimeline(const File& folder)
{
    return timelineFile(folder).existsAsFile() && performanceCameraSource(folder).getSize() > 0;
}

Result readVideoDeliverySettings(const File& folder, VideoDelivery& settings)
{
    const auto file = deliveryFile(folder);
    if (!file.exists())
        return Result::ok();

    const auto invalid = Result::fail("Could not read the take's video export settings. Using defaults.");
    juce::var data;
    if (file.getSize() <= 0 || file.getSize() > 4096 || juce::JSON::parse(file.loadFileAsString(), data).failed())
        return invalid;
    const auto* root = data.getDynamicObject();
    if (root == nullptr)
        return invalid;
    for (const auto* key : { "version", "layout", "resolution", "frameRate", "quality", "sampleRate", "audioBitrate" })
        if (!root->getProperty(key).isInt())
            return invalid;
    if (static_cast<int>(root->getProperty("version")) != 1 || !root->getProperty("preferHardware").isBool())
        return invalid;

    VideoDelivery saved {
        .layout = static_cast<VideoLayout>(static_cast<int>(root->getProperty("layout"))),
        .resolution = static_cast<int>(root->getProperty("resolution")),
        .frameRate = static_cast<int>(root->getProperty("frameRate")),
        .quality = static_cast<int>(root->getProperty("quality")),
        .sampleRate = static_cast<int>(root->getProperty("sampleRate")),
        .audioBitrate = static_cast<int>(root->getProperty("audioBitrate")),
        .preferHardware = static_cast<bool>(root->getProperty("preferHardware"))
    };
    if (!validDeliveryFormat(saved))
        return invalid;
    settings = saved;
    return Result::ok();
}

Result writeVideoDeliverySettings(const File& folder, const VideoDelivery& settings)
{
    if (!validDeliveryFormat(settings))
        return Result::fail("Could not save an unsupported video export format.");
    const auto root = juce::DynamicObject::Ptr(new juce::DynamicObject);
    root->setProperty("version", 1);
    root->setProperty("layout", static_cast<int>(settings.layout));
    root->setProperty("resolution", settings.resolution);
    root->setProperty("frameRate", settings.frameRate);
    root->setProperty("quality", settings.quality);
    root->setProperty("sampleRate", settings.sampleRate);
    root->setProperty("audioBitrate", settings.audioBitrate);
    root->setProperty("preferHardware", settings.preferHardware);
    return deliveryFile(folder).replaceWithText(juce::JSON::toString(juce::var(root.get()), true)) ? Result::ok()
        : Result::fail("Could not save the take's video export settings.");
}

Result writePerformanceVideoTimeline(const File& folder, VideoAudio audio, std::span<const VideoSpan> spans,
                                      std::int64_t originUs, int rate, std::int64_t frames, int fps, VideoLayout framing,
                                      int microphoneBits, int processedLatencySamples)
{
    if (!validTimeline(spans, originUs, rate, frames) || !deliveryFrameRate(fps) || !validFraming(framing)
        || (microphoneBits != 0 && !microphoneBitDepth(microphoneBits))
        || processedLatencySamples < 0 || processedLatencySamples > rate || (audio != VideoAudio::processed && processedLatencySamples != 0))
        return Result::fail("Could not align the camera with the audio take.");

    juce::DynamicObject::Ptr object = new juce::DynamicObject;
    object->setProperty("version", 1);
    object->setProperty("audio", audio == VideoAudio::practiceMix ? "practiceMix" : "processed");
    object->setProperty("sampleRate", rate);
    object->setProperty("fps", fps);
    object->setProperty("framing", static_cast<int>(framing));
    if (microphoneBits != 0)
        object->setProperty("microphoneBits", microphoneBits);
    if (processedLatencySamples != 0)
        object->setProperty("processedLatencySamples", processedLatencySamples);
    object->setProperty("frames", static_cast<juce::int64>(frames));
    object->setProperty("originUs", static_cast<juce::int64>(originUs));
    juce::Array<juce::var> entries;
    for (const auto& span : spans)
        entries.add(juce::var(juce::Array<juce::var> { static_cast<juce::int64>(span.beginUs),
            static_cast<juce::int64>(span.endUs), span.firstFrame, span.frames }));
    object->setProperty("spans", juce::var(std::move(entries)));
    const auto json = juce::JSON::toString(juce::var(object.get()), true);
    return timelineFile(folder).replaceWithText(json) ? Result::ok() : Result::fail("Could not save Video Timeline.json.");
}

Result readPerformanceVideoTimeline(const File& folder, VideoTimeline& timeline)
{
    const auto file = timelineFile(folder);
    const auto invalid = Result::fail("Could not read the saved video timing.");
    if (file.getSize() <= 0 || file.getSize() > 64 * 1024)
        return invalid;
    juce::var root;
    if (juce::JSON::parse(file.loadFileAsString(), root).failed() || root.getDynamicObject() == nullptr)
        return invalid;
    const auto& object = *root.getDynamicObject();
    const auto& version = object.getProperty("version");
    const auto audio = object.getProperty("audio").toString();
    const auto& rate = object.getProperty("sampleRate");
    const auto& frames = object.getProperty("frames");
    const auto& origin = object.getProperty("originUs");
    const auto& fps = object.getProperty("fps");
    const auto& framing = object.getProperty("framing");
    const auto& microphone = object.getProperty("microphoneBits");
    const auto& latency = object.getProperty("processedLatencySamples");
    const auto* entries = object.getProperty("spans").getArray();
    if (!version.isInt() || static_cast<int>(version) != 1 || (audio != "processed" && audio != "practiceMix")
        || !rate.isInt() || !integer(frames) || !integer(origin) || entries == nullptr
        || (!fps.isVoid() && (!fps.isInt() || !deliveryFrameRate(static_cast<int>(fps))))
        || (!framing.isVoid() && (!framing.isInt() || !validFraming(static_cast<VideoLayout>(static_cast<int>(framing)))))
        || (!microphone.isVoid() && (!microphone.isInt() || !microphoneBitDepth(static_cast<int>(microphone))))
        || (!latency.isVoid() && (!latency.isInt() || static_cast<int>(latency) < 0 || static_cast<int>(latency) > static_cast<int>(rate)
            || (audio != "processed" && static_cast<int>(latency) != 0)))
        || static_cast<std::size_t>(entries->size()) > maximumVideoSpans)
        return invalid;

    VideoTimeline loaded { audio == "practiceMix" ? VideoAudio::practiceMix : VideoAudio::processed,
                           static_cast<int>(rate), static_cast<juce::int64>(frames), static_cast<juce::int64>(origin), {} };
    if (!fps.isVoid())
        loaded.fps = static_cast<int>(fps);
    if (!framing.isVoid())
        loaded.framing = static_cast<VideoLayout>(static_cast<int>(framing));
    if (!microphone.isVoid())
        loaded.microphoneBits = static_cast<int>(microphone);
    if (!latency.isVoid())
        loaded.processedLatencySamples = static_cast<int>(latency);
    for (const auto& entry : *entries)
    {
        const auto* fields = entry.getArray();
        if (fields == nullptr || fields->size() != 4 || !integer((*fields)[0]) || !integer((*fields)[1])
            || !(*fields)[2].isInt() || !(*fields)[3].isInt())
            return invalid;
        loaded.spans.push_back({ static_cast<juce::int64>((*fields)[0]), static_cast<juce::int64>((*fields)[1]),
                                 static_cast<int>((*fields)[2]), static_cast<int>((*fields)[3]) });
    }
    if (!validTimeline(loaded.spans, loaded.originUs, loaded.sampleRate, loaded.frames))
        return invalid;
    timeline = std::move(loaded);
    return Result::ok();
}

std::vector<VideoCamera> parseFfmpegCameras(CameraBackend backend, const String& listing, bool audio)
{
    std::vector<VideoCamera> cameras;
    bool matchingSection = false, previousMatched = false;
    for (const auto& line : juce::StringArray::fromLines(listing))
    {
        if (line.containsIgnoreCase("video devices:") || line.containsIgnoreCase("DirectShow video devices ("))
        {
            matchingSection = !audio;
            previousMatched = false;
        }
        else if (line.containsIgnoreCase("audio devices:") || line.containsIgnoreCase("DirectShow audio devices"))
        {
            matchingSection = audio;
            previousMatched = false;
        }
        else if (backend == CameraBackend::avFoundation && matchingSection)
        {
            const auto entry = line.fromFirstOccurrenceOf("]", false, false).trimStart();
            const auto index = entry.substring(1).upToFirstOccurrenceOf("]", false, false);
            const auto name = entry.fromFirstOccurrenceOf("]", false, false).trim();
            if (entry.startsWithChar('[') && index.isNotEmpty() && index.containsOnly("0123456789")
                && name.isNotEmpty() && (audio || !name.startsWithIgnoreCase("Capture screen")))
                cameras.push_back({ name, index });
        }
        else if (backend == CameraBackend::directShow && line.containsChar('"'))
        {
            const auto name = line.fromFirstOccurrenceOf("\"", false, false).upToLastOccurrenceOf("\"", false, false);
            if (line.contains("Alternative name"))
            {
                if (previousMatched && name.isNotEmpty())
                    cameras.back().device = name;
            }
            else
            {
                const auto type = line.trimEnd();
                const auto explicitVideo = type.endsWith("(video)"), explicitAudio = type.endsWith("(audio)");
                previousMatched = name.isNotEmpty() && (explicitVideo || explicitAudio ? audio == explicitAudio : matchingSection);
                if (previousMatched)
                    cameras.push_back({ name, name });
            }
        }
    }
    return cameras;
}

std::vector<VideoCamera> parseAlsaCaptureDevices(const String& listing)
{
    std::vector<VideoCamera> inputs;
    for (const auto& line : juce::StringArray::fromLines(listing))
    {
        const auto fields = juce::StringArray::fromTokens(line, ":", {});
        if (fields.size() < 3 || !line.contains("capture "))
            continue;
        const auto address = juce::StringArray::fromTokens(fields[0].trim(), "-", {});
        if (address.size() != 2 || address[0].isEmpty() || address[1].isEmpty()
            || !address[0].containsOnly("0123456789") || !address[1].containsOnly("0123456789"))
            continue;
        const auto name = fields[1].trim();
        if (name.isNotEmpty())
            inputs.push_back({ name + " (" + fields[0].trim() + ")",
                               "plughw:" + String(address[0].getIntValue()) + "," + String(address[1].getIntValue()) });
    }
    return inputs;
}

#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
namespace
{
#if JUCE_WINDOWS
struct CloseWinHandle
{
    void operator()(void* handle) const noexcept { CloseHandle(handle); }
};
using WinHandle = std::unique_ptr<void, CloseWinHandle>;

WinHandle openWinFile(const wchar_t* path, SECURITY_ATTRIBUTES& attributes, DWORD create)
{
    const auto handle = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes,
                                    create, FILE_ATTRIBUTE_NORMAL, nullptr);
    return WinHandle(handle == INVALID_HANDLE_VALUE ? nullptr : handle);
}

std::wstring quoteWinArgument(const String& text)
{
    std::wstring output(1, L'"');
    std::size_t slashes = 0;
    for (const auto ch : std::wstring_view(text.toWideCharPointer()))
    {
        if (ch == L'\\')
            ++slashes;
        else
        {
            output.append(ch == L'"' ? slashes * 2 + 1 : slashes, L'\\');
            output += ch;
            slashes = 0;
        }
    }
    output.append(slashes * 2, L'\\');
    return output + L'"';
}

File findWindowsFfmpeg()
{
    const auto path = juce::SystemStats::getEnvironmentVariable("PATH", {});
    for (const auto& item : juce::StringArray::fromTokens(path, ";", "\""))
    {
        const auto directory = item.trim().unquoted();
        if (File::isAbsolutePath(directory))
        {
            const auto ffmpeg = File(directory).getChildFile("ffmpeg.exe");
            if (ffmpeg.existsAsFile())
                return ffmpeg;
        }
    }
    return {};
}
#endif

class Ffmpeg final
{
public:
    ~Ffmpeg() { terminate(); }

    void terminate()
    {
#if JUCE_WINDOWS
        if (running())
        {
            TerminateProcess(process.get(), 1);
            WaitForSingleObject(process.get(), INFINITE);
        }
        input.reset();
        process.reset();
#else
        if (running())
        {
            kill(pid, SIGKILL);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
            pid = -1;
        }
#endif
    }

    Result start(const juce::StringArray& arguments, const File& log, bool interactive = false)
    {
        juce::StringArray command { "ffmpeg", "-hide_banner", interactive ? "-stdin" : "-nostdin", "-loglevel", "error", "-n" };
        command.addArray(arguments);
#if JUCE_WINDOWS
        const auto executable = findWindowsFfmpeg();
        if (executable == File {})
            return Result::fail("FFmpeg was not found. Install FFmpeg and make it available on PATH.");
        SECURITY_ATTRIBUTES attributes { sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
        auto errorLog = openWinFile(log.getFullPathName().toWideCharPointer(), attributes, CREATE_ALWAYS);
        auto output = openWinFile(L"NUL", attributes, OPEN_EXISTING);
        HANDLE read = nullptr, write = nullptr;
        if (!errorLog || !output || !CreatePipe(&read, &write, &attributes, 0))
            return Result::fail("Could not prepare FFmpeg.");
        const WinHandle childInput(read);
        WinHandle parentInput(write);
        if (!SetHandleInformation(write, HANDLE_FLAG_INHERIT, 0))
            return Result::fail("Could not prepare FFmpeg input.");

        STARTUPINFOEXW startup {};
        startup.StartupInfo.cb = sizeof(startup);
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput = read;
        startup.StartupInfo.hStdOutput = output.get();
        startup.StartupInfo.hStdError = errorLog.get();
        SIZE_T attributeBytes = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeBytes);
        if (attributeBytes == 0)
            return Result::fail("Could not prepare FFmpeg handles.");
        std::vector<std::max_align_t> storage((attributeBytes + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
        startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &attributeBytes))
            return Result::fail("Could not prepare FFmpeg handles.");
        const juce::ScopeGuard freeAttributes { [&] { DeleteProcThreadAttributeList(startup.lpAttributeList); } };
        HANDLE inherited[] { read, output.get(), errorLog.get() };
        if (!UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                       inherited, sizeof(inherited), nullptr, nullptr))
            return Result::fail("Could not configure FFmpeg handles.");

        auto commandLine = quoteWinArgument(executable.getFullPathName());
        for (int i = 1; i < command.size(); ++i)
            commandLine += L" " + quoteWinArgument(command[i]);
        PROCESS_INFORMATION child {};
        if (!CreateProcessW(executable.getFullPathName().toWideCharPointer(), commandLine.data(), nullptr, nullptr,
                            TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, nullptr, &startup.StartupInfo, &child))
            return Result::fail("Could not start FFmpeg.");
        CloseHandle(child.hThread);
        process.reset(child.hProcess);
        input = std::move(parentInput);
        return Result::ok();
#else
       #if JUCE_MAC
        auto** environment = *_NSGetEnviron();
       #else
        auto** environment = environ;
       #endif
        std::vector<char*> argv;
        for (const auto& argument : command)
            argv.push_back(const_cast<char*>(argument.toRawUTF8()));
        argv.push_back(nullptr);

        posix_spawn_file_actions_t actions;
        auto error = posix_spawn_file_actions_init(&actions);
        if (error != 0)
            return Result::fail("Could not prepare FFmpeg.");
        error = posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, log.getFullPathName().toRawUTF8(),
                                                 O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (error == 0)
            error = posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
        if (error == 0)
            error = posix_spawnp(&pid, argv.front(), &actions, nullptr, argv.data(), environment);
       #if JUCE_MAC
        for (const auto* path : { "/opt/homebrew/bin/ffmpeg", "/usr/local/bin/ffmpeg", "/opt/local/bin/ffmpeg" })
            if (error == ENOENT)
                error = posix_spawn(&pid, path, &actions, nullptr, argv.data(), environment);
       #endif
        posix_spawn_file_actions_destroy(&actions);
        if (error != 0)
            pid = -1;
        if (error == ENOENT)
            return Result::fail("FFmpeg was not found. Install FFmpeg and make it available on PATH.");
        return error == 0 ? Result::ok() : Result::fail("Could not start FFmpeg.");
#endif
    }

    bool running()
    {
#if JUCE_WINDOWS
        return process && WaitForSingleObject(process.get(), 0) == WAIT_TIMEOUT;
#else
        if (pid < 0)
            return false;
        const auto result = waitpid(pid, &status, WNOHANG);
        if (result == 0 || (result < 0 && errno == EINTR))
            return true;
        pid = -1;
        if (result < 0)
            status = -1;
        return false;
#endif
    }

    bool succeeded() const
    {
#if JUCE_WINDOWS
        DWORD status = 0;
        return process && GetExitCodeProcess(process.get(), &status) && status == 0;
#else
        return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
    }

    bool interrupt()
    {
#if JUCE_WINDOWS
        DWORD sent = 0;
        return running() && input && WriteFile(input.get(), "q", 1, &sent, nullptr) && sent == 1
            && WaitForSingleObject(process.get(), 2000) == WAIT_OBJECT_0 && succeeded();
#else
        if (!running() || kill(pid, SIGINT) != 0)
            return false;
        const auto deadline = steady_clock::now() + seconds(2);
        while (running() && steady_clock::now() < deadline)
            std::this_thread::sleep_for(milliseconds(10));
        return !running() && WIFEXITED(status) && (WEXITSTATUS(status) == 0 || WEXITSTATUS(status) == 255);
#endif
    }

private:
#if JUCE_WINDOWS
    WinHandle process, input;
#else
    pid_t pid = -1;
    int status = -1;
#endif
};

String secondsText(std::int64_t us) { return String(static_cast<double>(us) / 1000000.0, 6); }

String readTail(const File& file)
{
    auto stream = file.createInputStream();
    if (!stream || stream->isExhausted())
        return {};
    constexpr auto limit = 4096;
    stream->setPosition(juce::jmax<std::int64_t>(0, stream->getTotalLength() - limit));
    juce::MemoryBlock bytes;
    stream->readIntoMemoryBlock(bytes, limit);
    return bytes.toString();
}

String failureDetail(const File& log) { return readTail(log).trim().getLastCharacters(300); }

void addCameraInput(juce::StringArray& arguments, const String& device, bool timestamps, const CameraMode& mode = {},
                    const String& microphone = {})
{
#if JUCE_MAC
    arguments.addArray({ "-f", "avfoundation" });
    if (timestamps)
        arguments.addArray({ "-use_wallclock_as_timestamps", "1" });
#elif JUCE_WINDOWS
    arguments.addArray({ "-f", "dshow" });
    if (timestamps)
        arguments.addArray({ "-use_wallclock_as_timestamps", "1" });
    if (mode.format.isNotEmpty())
        arguments.addArray({ mode.codec ? "-vcodec" : "-pixel_format", mode.format });
#else
    arguments.addArray({ "-f", "v4l2" });
    if (timestamps)
        arguments.addArray({ "-timestamps", "abs" });
    if (mode.format.isNotEmpty())
        arguments.addArray({ "-input_format", mode.format });
#endif
    if (mode.width > 0 && mode.height > 0 && mode.inputRate.isNotEmpty())
        arguments.addArray({ "-video_size", String(mode.width) + "x" + String(mode.height), "-framerate", mode.inputRate });
#if JUCE_MAC
    else
        arguments.addArray({ "-framerate", "30" });
    arguments.addArray({ "-i", device + ":" + (microphone.isEmpty() ? String("none") : microphone) });
#elif JUCE_WINDOWS
    arguments.addArray({ "-i", "video=" + device + (microphone.isEmpty() ? String {} : ":audio=" + microphone) });
#else
    arguments.addArray({ "-i", device });
    if (microphone.isNotEmpty())
        arguments.addArray({ "-thread_queue_size", "64", "-use_wallclock_as_timestamps", "1", "-f", "alsa", "-i", microphone });
#endif
}

void addPreviewOutput(juce::StringArray& arguments, const File& frame)
{
    // Keep the preview queue shallow and take frames as they arrive, without waiting to resample them.
    const auto path = frame.getFullPathName().replace("\\", "\\\\").replace("'", "\\'").replace("|", "\\|");
    const auto target = "[f=image2:update=1:atomic_writing=1:onfail=ignore]" + path + "|[f=null]-";
    arguments.addArray({ "-map", "0:v:0", "-an", "-vf",
        "setpts=PTS-STARTPTS,select='isnan(prev_selected_t)+gte(t-prev_selected_t,0.030)',"
        "scale=w='min(640,iw)':h='min(360,ih)':force_original_aspect_ratio=decrease:force_divisible_by=2:flags=fast_bilinear",
        "-c:v", "mjpeg", "-q:v", "5", "-threads", "1", "-fps_mode", "passthrough", "-enc_time_base:v", "1:1000",
        "-f", "tee", "-use_fifo", "1",
        "-fifo_options", "queue_size=2:drop_pkts_on_overflow=1", target });
}

std::int64_t readProgress(const File& progress, juce::StringRef key)
{
    const auto tail = readTail(progress);
    const auto lines = juce::StringArray::fromLines(tail.upToLastOccurrenceOf("\n", false, false));
    for (auto i = lines.size(); i-- > 0;)
        if (lines[i].startsWith(key))
            return lines[i].substring(key.length()).getLargeIntValue();
    return 0;
}

Result encodePerformance(const juce::StringArray& arguments, const File& destination, double duration,
                         std::int64_t minimumFrames, const ExportControl& control, int audioBitrate = 192)
{
    const auto exists = [&destination] { return Result::fail(destination.getFileName() + " already exists."); };
    if (destination.exists())
        return exists();
    const auto canceled = [&control] { return control.canceled && control.canceled(); };
    if (canceled())
        return Result::fail("Video export was canceled.");

    const juce::TemporaryFile log(".log"), progress(".progress"), output(destination);
    juce::StringArray command { "-progress", progress.getFile().getFullPathName(), "-stats_period", "0.25",
        "-abort_on", "empty_output_stream" };
    command.addArray(arguments);
    if (audioBitrate > 0)
        command.addArray({ "-c:a", "aac", "-b:a", String(audioBitrate) + "k" });
    else
        command.addArray({ "-c:a", "copy" });
    command.addArray({ "-movflags", "+faststart", "-f", "mp4", output.getFile().getFullPathName() });
    Ffmpeg encoder;
    if (const auto started = encoder.start(command, log.getFile()); started.failed())
        return started;
    while (encoder.running())
    {
        if (canceled())
            return Result::fail("Video export was canceled.");
        if (control.progress)
        {
            const auto encodedUs = readProgress(progress.getFile(), "out_time_us=");
            control.progress(static_cast<float>(std::clamp(encodedUs / (duration * 1000000.0), 0.0, 0.99)));
        }
        std::this_thread::sleep_for(milliseconds(50));
    }
    if (canceled())
        return Result::fail("Video export was canceled.");
    if (!encoder.succeeded())
        return Result::fail("Could not export the performance video. " + failureDetail(log.getFile()));
    if (readProgress(progress.getFile(), "frame=") < minimumFrames)
        return Result::fail("The camera footage ended before the audio take finished.");
    if (destination.exists())
        return exists();
    if (!output.overwriteTargetFileWithTemporary())
        return Result::fail("Could not save " + destination.getFileName() + " in the take folder.");
    if (control.progress)
        control.progress(1.0f);
    return Result::ok();
}
} // namespace
#endif

#if JUCE_MAC || JUCE_WINDOWS
static std::vector<VideoCamera> listFfmpegInputs(bool audio, String* diagnostic)
{
    const juce::TemporaryFile log(".log");
    Ffmpeg process;
   #if JUCE_MAC
    constexpr auto backend = CameraBackend::avFoundation;
    const juce::StringArray arguments { "-loglevel", "info", "-f", "avfoundation", "-list_devices", "true", "-i", "" };
   #else
    constexpr auto backend = CameraBackend::directShow;
    const juce::StringArray arguments { "-loglevel", "info", "-f", "dshow", "-list_devices", "true", "-i", "dummy" };
   #endif
    if (const auto started = process.start(arguments, log.getFile()); started.failed())
    {
        if (diagnostic != nullptr)
            *diagnostic = started.getErrorMessage();
        return {};
    }
    const auto deadline = steady_clock::now() + seconds(5);
    while (process.running() && steady_clock::now() < deadline)
        std::this_thread::sleep_for(milliseconds(20));
    process.terminate();
    if (log.getFile().getSize() <= 128 * 1024)
    {
        auto inputs = parseFfmpegCameras(backend, log.getFile().loadFileAsString(), audio);
        if (!inputs.empty())
            return inputs;
    }
    if (diagnostic != nullptr)
        *diagnostic = audio ? "FFmpeg found no microphone inputs. Check your audio devices and microphone permissions."
                           : "FFmpeg found no usable webcam. Check the connection, camera permissions, and FFmpeg's camera support.";
    return {};
}
#endif

std::vector<VideoCamera> availableVideoCameras(String* diagnostic)
{
    const auto report = [diagnostic](const String& message) { if (diagnostic != nullptr) *diagnostic = message; };
    report({});
#if JUCE_LINUX
    std::vector<VideoCamera> cameras;
    bool foundDevice = false, accessDenied = false;
    for (const auto& device : File("/dev").findChildFiles(File::findFiles, false, "video*"))
    {
        const auto number = device.getFileName().substring(5);
        if (number.isEmpty() || !number.containsOnly("0123456789"))
            continue;
        foundDevice = true;
        const auto path = device.getFullPathName();
        const auto fd = open(path.toRawUTF8(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd == -1)
        {
            accessDenied = accessDenied || errno == EACCES || errno == EPERM;
            continue;
        }
        v4l2_capability info {};
        const auto queried = ioctl(fd, VIDIOC_QUERYCAP, &info) == 0;
        close(fd);
        const auto caps = (info.capabilities & V4L2_CAP_DEVICE_CAPS) != 0 ? info.device_caps : info.capabilities;
        if (queried && (caps & V4L2_CAP_VIDEO_CAPTURE) != 0 && (caps & V4L2_CAP_STREAMING) != 0)
        {
            const auto name = String::fromUTF8(reinterpret_cast<const char*>(info.card), sizeof(info.card));
            cameras.push_back({ name + " (" + device.getFileName() + ")", path });
        }
    }
    if (cameras.empty())
        report(!foundDevice ? "Linux has no video device for the webcam. Check the USB connection and try a direct port."
                            : accessDenied ? "Linux found a video device but denied access. Check your camera permissions."
                            : "Linux found video devices but none reported a compatible capture stream.");
    return cameras;
#elif JUCE_MAC || JUCE_WINDOWS
    return listFfmpegInputs(false, diagnostic);
#else
    report("Webcam recording is unavailable on this platform.");
    return {};
#endif
}

std::vector<VideoCamera> availableCameraMicrophones(String* diagnostic)
{
    if (diagnostic != nullptr)
        *diagnostic = {};
#if JUCE_LINUX
    auto inputs = parseAlsaCaptureDevices(File("/proc/asound/pcm").loadFileAsString());
    if (inputs.empty() && diagnostic != nullptr)
        *diagnostic = "Linux found no ALSA microphone inputs.";
    return inputs;
#elif JUCE_MAC || JUCE_WINDOWS
    return listFfmpegInputs(true, diagnostic);
#else
    if (diagnostic != nullptr)
        *diagnostic = "Camera microphone recording is unavailable on this platform.";
    return {};
#endif
}

std::vector<CameraMode> availableCameraModes(const String& device)
{
    std::vector<CameraMode> modes;
#if JUCE_LINUX
    const auto fd = open(device.toRawUTF8(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return modes;
    const juce::ScopeGuard descriptor { [fd] { close(fd); } };
    v4l2_fmtdesc format {};
    format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    for (; format.index < 64 && ioctl(fd, VIDIOC_ENUM_FMT, &format) == 0; ++format.index)
    {
        String inputFormat;
        switch (format.pixelformat)
        {
            case V4L2_PIX_FMT_MJPEG: case V4L2_PIX_FMT_JPEG: inputFormat = "mjpeg"; break;
            case V4L2_PIX_FMT_H264: inputFormat = "h264"; break;
            case V4L2_PIX_FMT_YUYV: inputFormat = "yuyv422"; break;
            case V4L2_PIX_FMT_UYVY: inputFormat = "uyvy422"; break;
            case V4L2_PIX_FMT_NV12: inputFormat = "nv12"; break;
            case V4L2_PIX_FMT_RGB24: inputFormat = "rgb24"; break;
            default: continue;
        }
        v4l2_frmsizeenum size {};
        size.pixel_format = format.pixelformat;
        for (; size.index < 128 && ioctl(fd, VIDIOC_ENUM_FRAMESIZES, &size) == 0; ++size.index)
        {
            if (size.type != V4L2_FRMSIZE_TYPE_DISCRETE
                || !cameraDimensions(static_cast<int>(size.discrete.width), static_cast<int>(size.discrete.height)))
                continue;
            v4l2_frmivalenum interval {};
            interval.pixel_format = format.pixelformat;
            interval.width = size.discrete.width;
            interval.height = size.discrete.height;
            for (; interval.index < 128 && ioctl(fd, VIDIOC_ENUM_FRAMEINTERVALS, &interval) == 0; ++interval.index)
            {
                if (interval.type != V4L2_FRMIVAL_TYPE_DISCRETE || interval.discrete.numerator == 0)
                    continue;
                const auto rate = static_cast<double>(interval.discrete.denominator) / interval.discrete.numerator;
                if (rate < 23.9 || rate > 60.1)
                    continue;
                const auto fps = juce::roundToInt(rate);
                if (std::abs(rate - fps) <= 0.075)
                    addCameraMode(modes, { static_cast<int>(interval.width), static_cast<int>(interval.height), fps,
                        String(interval.discrete.denominator) + "/" + String(interval.discrete.numerator), inputFormat,
                        (format.flags & V4L2_FMT_FLAG_COMPRESSED) != 0 });
            }
        }
    }
#elif JUCE_MAC || JUCE_WINDOWS
    const juce::TemporaryFile log(".log");
    Ffmpeg query;
   #if JUCE_MAC
    constexpr auto backend = CameraBackend::avFoundation;
    const juce::StringArray command { "-loglevel", "info", "-f", "avfoundation", "-video_size", "2x2",
                                     "-framerate", "1", "-i", device + ":none", "-f", "null", "-" };
   #else
    constexpr auto backend = CameraBackend::directShow;
    const juce::StringArray command { "-loglevel", "info", "-f", "dshow", "-list_options", "true", "-i", "video=" + device };
   #endif
    if (query.start(command, log.getFile()).wasOk())
    {
        const auto deadline = steady_clock::now() + seconds(3);
        while (query.running() && steady_clock::now() < deadline)
            std::this_thread::sleep_for(milliseconds(20));
        query.terminate();
        if (log.getFile().getSize() <= 128 * 1024)
            modes = parseFfmpegCameraModes(backend, log.getFile().loadFileAsString());
    }
#else
    juce::ignoreUnused(device);
#endif
    std::sort(modes.begin(), modes.end(), [](const CameraMode& a, const CameraMode& b)
    {
        return std::tuple(a.height, a.width, a.fps) < std::tuple(b.height, b.width, b.fps);
    });
    return modes;
}

struct CameraPreview::Worker
{
    std::mutex settings;
    std::condition_variable changed;
    String requested;
    CameraMode requestedMode;
    Snapshot latest;
    unsigned revision = 0;
    bool recording = false, closing = false;

#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    // The idle process holds this lock until it has released the device. Only the Recorder worker waits for it.
    std::mutex idleCamera;
    File directory;
    std::thread thread;

    Worker()
    {
       #if JUCE_WINDOWS
        const auto candidate = File::getSpecialLocation(File::tempDirectory).getChildFile("cyfrin-camera-" + juce::Uuid().toString());
        if (candidate.createDirectory().wasOk())
            directory = candidate;
       #else
        std::string path = "/tmp/cyfrin-camera-XXXXXX";
        if (mkdtemp(path.data()) != nullptr)
            directory = File(path.c_str());
       #endif
        if (directory != File {})
        {
            try
            {
                thread = std::thread([this]
                {
                    try { run(); }
                    catch (const std::exception&)
                    {
                        const std::scoped_lock lock(settings);
                        latest = { {}, "Could not display the camera preview" };
                    }
                });
            }
            catch (const std::exception&)
            {
                directory.deleteRecursively();
                directory = File {};
            }
        }
    }

    ~Worker()
    {
        {
            const std::scoped_lock lock(settings);
            closing = true;
        }
        changed.notify_one();
        if (thread.joinable())
            thread.join();
        if (directory != File {})
            directory.deleteRecursively();
    }

    void run()
    {
        std::unique_lock<std::mutex> camera;
        Ffmpeg preview;
        const auto log = directory.getChildFile("preview.log");
        const auto idleFrame = directory.getChildFile("idle.jpg");
        File source;
        std::filesystem::path sourcePath;
        std::optional<std::filesystem::file_time_type> lastModified;
        auto lastFrame = steady_clock::now();
        auto retryAt = steady_clock::time_point::max();
        unsigned applied = 0;
        auto release = [&]
        {
            preview.terminate();
            if (camera.owns_lock())
                camera.unlock();
        };

        std::unique_lock lock(settings);
        while (!closing)
        {
            if (applied != revision || steady_clock::now() >= retryAt)
            {
                retryAt = steady_clock::time_point::max();
                lock.unlock();
                release();
                lock.lock();
                if (closing)
                    break;
                applied = revision;
                const auto device = requested;
                const auto mode = requestedMode;
                source = device.isEmpty() ? File {} : directory.getChildFile(recording ? "recording.jpg" : "idle.jpg");
               #if JUCE_WINDOWS
                sourcePath = source.getFullPathName().toWideCharPointer();
               #else
                sourcePath = source.getFullPathName().toStdString();
               #endif
                lastModified.reset();
                lastFrame = steady_clock::now();
                if (source == idleFrame)
                {
                    // Reserve the camera before checking the request again so capture can safely wait for its release.
                    lock.unlock();
                    camera = std::unique_lock(idleCamera);
                    lock.lock();
                    if (closing || revision != applied)
                        continue;
                    lock.unlock();
                    idleFrame.deleteFile();
                    juce::StringArray arguments { "-filter_threads", "1" };
                    addCameraInput(arguments, device, false, mode);
                    addPreviewOutput(arguments, idleFrame);
                    const auto opened = preview.start(arguments, log);
                    lock.lock();
                    if (opened.failed())
                    {
                        camera.unlock();
                        source = File {};
                        if (revision == applied)
                        {
                            latest = { {}, opened.getErrorMessage() };
                            retryAt = steady_clock::now() + seconds(3);
                        }
                    }
                }
            }

            if (source != File {} && applied == revision)
            {
                lock.unlock();
                // JUCE reports whole seconds on Linux, so use the filesystem's higher-resolution clock.
                std::error_code fileError;
                const auto modified = std::filesystem::last_write_time(sourcePath, fileError);
                juce::Image image;
                if (!fileError && modified != lastModified)
                {
                    lastModified = modified;
                    const auto size = source.getSize();
                    if (size > 0 && size <= 1024 * 1024)
                        image = juce::ImageFileFormat::loadFrom(source);
                    if (image.isValid())
                        lastFrame = steady_clock::now();
                }
                const auto exited = camera.owns_lock() && !preview.running();
                const auto timedOut = steady_clock::now() - lastFrame > seconds(lastModified ? 2 : 6);
                String error;
                if (exited || timedOut)
                {
                    error = exited ? failureDetail(log) : String {};
                    if (error.isEmpty())
                        error = "Camera preview unavailable";
                    if (camera.owns_lock())
                    {
                        release();
                        source = File {};
                        retryAt = steady_clock::now() + seconds(3);
                    }
                }
                lock.lock();
                if (revision == applied)
                {
                    if (error.isNotEmpty())
                        latest = { {}, std::move(error) };
                    else if (image.isValid())
                        latest = { std::move(image), {} };
                }
            }

            const auto updated = [&] { return closing || applied != revision; };
            if (retryAt != steady_clock::time_point::max())
                changed.wait_until(lock, retryAt, updated);
            else if (source == File {})
                changed.wait(lock, updated);
            else
                changed.wait_for(lock, milliseconds(cameraPreviewPollMs), updated);
        }
        lock.unlock();
        release();
    }
#endif
};

CameraPreview::CameraPreview() : worker(std::make_unique<Worker>()) {}
CameraPreview::~CameraPreview() = default;

void CameraPreview::show(const String& device)
{
    show(device, {});
}

void CameraPreview::show(const String& device, const CameraMode& mode)
{
    {
        const std::scoped_lock lock(worker->settings);
        if (worker->requested == device && worker->requestedMode == mode)
            return;
        worker->requested = device;
        worker->requestedMode = mode;
        worker->latest = {};
        if (device.isNotEmpty())
        {
           #if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
            worker->latest.message = worker->directory == File {} ? "Could not start camera preview"
                : String::fromUTF8("Opening camera preview…");
           #else
            worker->latest.message = "Camera preview is unavailable on this platform";
           #endif
        }
        ++worker->revision;
    }
    worker->changed.notify_one();
}

std::vector<CameraMode> CameraPreview::findModes(const String& device)
{
    show({});
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    const std::scoped_lock handoff(worker->idleCamera);
#endif
    return availableCameraModes(device);
}

CameraPreview::Snapshot CameraPreview::snapshot() const
{
    const std::scoped_lock lock(worker->settings);
    return worker->latest;
}

File CameraPreview::beginCapture()
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    if (worker->directory != File {})
    {
        const auto frame = worker->directory.getChildFile("recording.jpg");
        frame.deleteFile();
        {
            const std::scoped_lock lock(worker->settings);
            worker->recording = true;
            ++worker->revision;
        }
        worker->changed.notify_one();
        const std::scoped_lock handoff(worker->idleCamera);
        return frame;
    }
#endif
    return {};
}

void CameraPreview::endCapture()
{
    {
        const std::scoped_lock lock(worker->settings);
        worker->recording = false;
        ++worker->revision;
    }
    worker->changed.notify_one();
}

struct PerformanceVideo::Capture
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    explicit Capture(const File& folder)
        : media(performanceCameraSource(folder)), progress(folder.getChildFile("Camera.progress")),
          log(folder.getChildFile("Camera.log")) {}

    const File media, progress, log;
    Ffmpeg process;
    std::shared_ptr<CameraPreview> preview;
    std::int64_t originUs = 0;
    int fps = 30;
    VideoLayout framing = VideoLayout::original;
    bool microphone = false;
    int processedLatency = 0;
    bool keepSource = false;
#else
    explicit Capture(const File&) {}
#endif
};

PerformanceVideo::PerformanceVideo(const File& folder) : capture(std::make_unique<Capture>(folder)) {}

PerformanceVideo::~PerformanceVideo()
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    const auto media = capture->media;
    const auto keepSource = capture->keepSource;
    const auto temporaryFiles = { capture->progress, capture->log };
    auto preview = std::move(capture->preview);
    capture.reset();
    if (preview)
        preview->endCapture();
    for (const auto& file : temporaryFiles)
        file.deleteFile();
    if (!keepSource || media.getSize() == 0)
        media.deleteFile();
#endif
}

Result PerformanceVideo::start(const VideoOptions& options, const std::function<bool()>& opening)
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    const auto& camera = options.camera;
    const auto& mode = options.mode;
    if (mode.fps != 0 && (!deliveryFrameRate(mode.fps) || !cameraDimensions(mode.width, mode.height) || mode.inputRate.isEmpty()))
        return Result::fail("Choose a supported camera format.");
    capture->fps = mode.fps == 0 ? 30 : mode.fps;
    capture->framing = options.framing;
    capture->processedLatency = options.audio == VideoAudio::processed ? std::max(0, options.processedLatencySamples) : 0;
    File previewFrame;
    if (options.preview)
    {
        previewFrame = options.preview->beginCapture();
        if (previewFrame != File {})
            capture->preview = options.preview;
    }
    if (!opening())
        return Result::fail("Camera recording was canceled.");
    auto microphone = options.microphone;
    for (;;)
    {
        if (!opening())
            return Result::fail("Camera recording was canceled.");
        capture->originUs = videoTimeUs();
        const auto wallUs = duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
        // Rebase both camera streams to the host clock origin used by the guitar recording.
        const auto relative = "PTS-" + secondsText(wallUs) + "/TB";
        auto filter = "setpts=" + relative;
        if (mode.fps == 0)
            filter += ",scale=w='min(1280,iw)':h='min(720,ih)':force_original_aspect_ratio=decrease:force_divisible_by=2";
        juce::StringArray arguments { "-progress", capture->progress.getFullPathName(), "-stats_period", "0.25", "-copyts" };
       #if JUCE_LINUX
        if (microphone.isNotEmpty())
            arguments.addArray({ "-thread_queue_size", "8" });
       #endif
        addCameraInput(arguments, camera, true, mode, microphone);
        arguments.addArray({ "-map", "0:v:0", "-filter_threads", "1", "-vf", filter,
            "-c:v", "libx264", "-preset", "ultrafast", "-tune", "zerolatency", "-crf", "21",
            "-pix_fmt", "yuv420p", "-threads:v", "2", "-enc_time_base:v", "1:1000", "-fps_mode", "vfr" });
        if (microphone.isEmpty())
            arguments.add("-an");
        else
        {
           #if JUCE_LINUX
            arguments.addArray({ "-map", "1:a:0" });
           #else
            arguments.addArray({ "-map", "0:a:0" });
           #endif
            arguments.addArray({ "-af", "asetpts=" + relative, "-c:a", "pcm_s24le", "-ac", "2" });
        }
        arguments.addArray({ "-avoid_negative_ts", "disabled", "-fs", "2147483648", "-f", "matroska", capture->media.getFullPathName() });
        if (previewFrame != File {})
            addPreviewOutput(arguments, previewFrame);
   #if JUCE_WINDOWS
        const auto started = capture->process.start(arguments, capture->log, true);
   #else
        const auto started = capture->process.start(arguments, capture->log);
   #endif
        if (started.failed())
            return started;
        const auto deadline = steady_clock::now() + seconds(6);
        while (opening() && capture->process.running() && steady_clock::now() < deadline)
        {
            if (readProgress(capture->progress, "frame=") > 0)
            {
                capture->microphone = microphone.isNotEmpty();
                return Result::ok();
            }
            std::this_thread::sleep_for(milliseconds(20));
        }
        capture->process.interrupt();
        capture->process.terminate();
        const auto detail = failureDetail(capture->log);
        if (microphone.isEmpty() || !opening() || !capture->media.deleteFile() || !capture->progress.deleteFile())
            return Result::fail("Could not open the selected camera." + (detail.isEmpty() ? String {} : " " + detail));
        microphone = {};
    }
#else
    juce::ignoreUnused(options, opening);
    return Result::fail("Webcam recording is unavailable on this platform.");
#endif
}

Result PerformanceVideo::stop(bool keepSource)
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    capture->keepSource = keepSource;
    const auto finished = capture->process.interrupt();
    capture->process.terminate();
    if (auto preview = std::exchange(capture->preview, {}))
        preview->endCapture();
    if (finished && capture->media.getSize() > 0)
        return Result::ok();
    const auto detail = failureDetail(capture->log);
    return Result::fail("The camera stopped before the take finished." + (detail.isEmpty() ? String {} : " " + detail));
#else
    juce::ignoreUnused(keepSource);
    return Result::fail("Webcam recording is unavailable on this platform.");
#endif
}

bool PerformanceVideo::recording()
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    return capture->process.running();
#else
    return false;
#endif
}

bool PerformanceVideo::recordingMicrophone() const noexcept
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    return capture->microphone;
#else
    return false;
#endif
}

Result PerformanceVideo::saveMicrophone(const File& destination, std::span<const VideoSpan> spans, int rate, std::int64_t frames,
                                        int bits, const ExportControl& control) const
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    return exportCameraMicrophone(capture->media, destination, spans, capture->originUs, rate, frames, bits, control);
#else
    juce::ignoreUnused(destination, spans, rate, frames, bits, control);
    return Result::fail("Camera microphone recording is unavailable on this platform.");
#endif
}

Result PerformanceVideo::saveTimeline(VideoAudio audio, std::span<const VideoSpan> spans, int rate, std::int64_t frames,
                                     int bits) const
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    return writePerformanceVideoTimeline(capture->media.getParentDirectory(), audio, spans, capture->originUs,
                                        rate, frames, capture->fps, capture->framing, capture->microphone ? bits : 0,
                                        std::min(rate, capture->processedLatency));
#else
    juce::ignoreUnused(audio, spans, rate, frames, bits);
    return Result::fail("Webcam recording is unavailable on this platform.");
#endif
}

Result exportPerformanceVideo(const File& cameraMedia, const File& audio, const File& destination,
                              std::span<const VideoSpan> spans, std::int64_t originUs, int rate, std::int64_t frames,
                              const ExportControl& control, int fps, VideoLayout framing, int processedLatencySamples)
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    if (!validTimeline(spans, originUs, rate, frames) || !deliveryFrameRate(fps) || !validFraming(framing)
        || processedLatencySamples < 0 || processedLatencySamples > rate)
        return Result::fail("Could not align the camera with the audio take.");

    String select, timestamps;
    for (const auto& span : spans)
    {
        const auto start = span.beginUs - originUs, end = span.endUs - originUs;
        const auto range = "gte(t," + secondsText(start) + ")*lt(t," + secondsText(end) + ")";
        const auto duration = static_cast<double>(span.frames) / rate;
        const auto offset = static_cast<double>(span.firstFrame) / rate;
        const auto speed = duration * 1000000.0 / static_cast<double>(end - start);
        if (select.isNotEmpty())
        {
            select += "+";
            timestamps += "+";
        }
        select += range;
        timestamps += "(" + range.replace("(t,", "(T,") + ")*(" + String(offset, 9)
            + "+(T-" + secondsText(start) + ")*" + String(speed, 9) + ")";
    }

    const auto duration = static_cast<double>(frames) / rate;
    const juce::TemporaryFile script(".filters");
    auto filter = "[0:v]select='" + select + "',setpts='(" + timestamps
        + ")/TB',fps=" + String(fps) + ":start_time=0,tpad=stop_mode=clone:stop_duration=0.15";
    if (framing != VideoLayout::original)
    {
        const String ratio = framing == VideoLayout::landscape ? "16/9" : framing == VideoLayout::portrait ? "9/16" : "1";
        filter += ",crop=w='trunc(min(iw,ih*" + ratio + ")/2)*2':h='trunc(min(ih,iw/(" + ratio + "))/2)*2',setsar=1";
    }
    filter += "[v]";
    if (!script.getFile().replaceWithText(filter))
        return Result::fail("Could not write the video timing data.");

    juce::StringArray args { "-copyts", "-i", cameraMedia.getFullPathName(), "-i", audio.getFullPathName(),
        "-filter_complex_threads", "1", "-filter_complex_script", script.getFile().getFullPathName(), "-map", "[v]",
        "-map", "1:a:0", "-c:v", "libx264", "-preset", "veryfast", "-crf", "21", "-pix_fmt", "yuv420p", "-threads", "2",
        "-t", String(duration, 9) };
    if (processedLatencySamples > 0)
    {
        const auto advance = std::min<std::int64_t>(processedLatencySamples, frames - 1);
        args.addArray({ "-af", "atrim=start_sample=" + String(static_cast<juce::int64>(advance))
            + ",asetpts=PTS-STARTPTS,apad=whole_len=" + String(static_cast<juce::int64>(frames)) });
    }
    return encodePerformance(args, destination, duration, std::max<std::int64_t>(1, frames * fps / rate), control);
#else
    juce::ignoreUnused(cameraMedia, audio, destination, spans, originUs, rate, frames, control, fps, framing, processedLatencySamples);
    return Result::fail("Webcam recording is unavailable on this platform.");
#endif
}

Result exportCameraMicrophone(const File& source, const File& destination, std::span<const VideoSpan> spans,
                               std::int64_t originUs, int rate, std::int64_t frames, int bits,
                               const ExportControl& control)
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    if (!validTimeline(spans, originUs, rate, frames) || !microphoneBitDepth(bits)
        || spans.back().endUs - originUs > duration_cast<microseconds>(hours(24)).count())
        return Result::fail("The saved timeline cannot align the camera microphone.");
    if (destination.exists())
        return Result::fail("A camera microphone stem already exists.");
    const auto canceled = [&] { return control.canceled && control.canceled(); };
    if (canceled())
        return Result::fail("Camera microphone export was canceled.");
    const auto sample = [rate, originUs](std::int64_t time)
    {
        return static_cast<juce::int64>(std::llround((time - originUs) * static_cast<double>(rate) / 1000000.0));
    };
    auto filter = "[0:a:0]aresample=" + String(rate) + ":async=1000:first_pts=0,apad=whole_len=" + String(sample(spans.back().endUs));
    if (spans.size() > 1)
        filter += ",asplit=" + String(spans.size());
    for (std::size_t index = 0; index < spans.size(); ++index)
        filter += "[s" + String(index) + "]";
    String outputs;
    for (std::size_t index = 0; index < spans.size(); ++index)
    {
        const auto& span = spans[index];
        const auto start = sample(span.beginUs), end = sample(span.endUs);
        const auto sourceRate = std::llround((end - start) * static_cast<double>(rate) / span.frames);
        if (sourceRate < rate / 2 || sourceRate > rate * 2)
            return Result::fail("The camera microphone timing exceeds the supported drift range.");
        const auto output = "[a" + String(index) + "]";
        filter += ";[s" + String(index) + "]atrim=start_sample=" + String(start) + ":end_sample=" + String(end)
            + ",asetpts=PTS-STARTPTS,asetrate=" + String(static_cast<juce::int64>(sourceRate)) + ",aresample=" + String(rate)
            + ",apad=whole_len=" + String(span.frames) + ",atrim=end_sample=" + String(span.frames) + output;
        outputs += output;
    }
    const auto stream = spans.size() == 1 ? String("[a0]") : String("[out]");
    if (spans.size() > 1)
        filter += ";" + outputs + "concat=n=" + String(spans.size()) + ":v=0:a=1" + stream;
    const juce::TemporaryFile script(".filters"), log(".log"), output(destination);
    if (!script.getFile().replaceWithText(filter))
        return Result::fail("Could not prepare the camera microphone timing.");
    const auto codec = bits == 32 ? String("pcm_f32le") : "pcm_s" + String(bits) + "le";
    const juce::StringArray args { "-i", source.getFullPathName(), "-filter_complex_threads", "1", "-filter_complex_script",
        script.getFile().getFullPathName(), "-map", stream, "-c:a", codec, "-f", "wav", output.getFile().getFullPathName() };
    Ffmpeg encoder;
    if (const auto started = encoder.start(args, log.getFile()); started.failed())
        return started;
    while (encoder.running())
    {
        if (canceled())
            return Result::fail("Camera microphone export was canceled.");
        std::this_thread::sleep_for(milliseconds(50));
    }
    if (canceled())
        return Result::fail("Camera microphone export was canceled.");
    if (!encoder.succeeded())
        return Result::fail("Could not save the camera microphone. " + failureDetail(log.getFile()));
    if (destination.exists() || !output.overwriteTargetFileWithTemporary())
        return Result::fail("Could not publish the camera microphone stem.");
    return Result::ok();
#else
    juce::ignoreUnused(source, destination, spans, originUs, rate, frames, bits, control);
    return Result::fail("Camera microphone recording is unavailable on this platform.");
#endif
}

namespace
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
String videoOffsetFilter(double offset)
{
    if (offset > 0.0)
        return "tpad=start_mode=clone:start_duration=" + String(offset, 3);
    if (offset < 0.0)
        return "trim=start=" + String(-offset, 3) + ",setpts=PTS-STARTPTS,tpad=stop_mode=clone:stop_duration=" + String(-offset, 3);
    return {};
}

void addOriginalVideoEncoding(juce::StringArray& arguments, bool trimmed, const String& sync)
{
    if (!trimmed && sync.isEmpty())
    {
        arguments.addArray({ "-c:v", "copy" });
        return;
    }
    if (sync.isNotEmpty())
        arguments.addArray({ "-vf", sync, "-filter_threads", "1" });
    arguments.addArray({ "-c:v", "libx264", "-crf", "18", "-preset", "veryfast", "-threads", "2" });
}
#endif
}

Result replacePerformanceSoundtrack(const File& video, const File& audio, const File& destination,
                                    int rate, std::int64_t frames, const ExportControl& control,
                                    std::span<const VideoMixStem> stems, const TakeEdit& edit)
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    if (rate <= 0 || !edit.valid(frames) || !video.existsAsFile() || !audio.existsAsFile())
        return Result::fail("Choose a saved performance and its reamped WAV.");
    const auto end = edit.endFrame(frames);
    const auto length = end - edit.start;
    const auto duration = static_cast<double>(length) / rate;
    const auto offset = edit.videoOffsetMs / 1000.0;
    if (std::abs(offset) >= duration)
        return Result::fail("The video sync adjustment must be shorter than the edited take.");

    const auto audioFilter = [&](TakeTrack track, float level = 0.0f)
    {
        auto filter = "atrim=start_sample=" + String(edit.start) + ":end_sample=" + String(end) + ",asetpts=PTS-STARTPTS";
        const auto gain = edit.forTrack(track).gainDb + level;
        if (gain != 0.0f)
            filter += ",volume=" + String(gain, 4) + "dB";
        if (edit.fadeIn > 0)
            filter += ",afade=t=in:ns=" + String(edit.fadeIn);
        if (edit.fadeOut > 0)
            filter += ",afade=t=out:ss=" + String(length - edit.fadeOut) + ":ns=" + String(edit.fadeOut);
        return filter;
    };
    juce::StringArray arguments;
    if (edit.start != 0)
        arguments.addArray({ "-ss", String(static_cast<double>(edit.start) / rate, 9) });
    arguments.addArray({ "-i", video.getFullPathName(), "-i", audio.getFullPathName() });
    String audioStream = "1:a:0";
    if (!stems.empty())
    {
        auto filter = "[1:a]" + audioFilter(TakeTrack::processed) + "[guitar];";
        String mix = "[guitar]";
        for (std::size_t index = 0; index < stems.size(); ++index)
        {
            const auto& stem = stems[index];
            if (!stem.file.existsAsFile() || !std::isfinite(stem.levelDb))
                return Result::fail("Choose a valid audio stem and mix level.");
            const auto pad = "[stem" + String(index) + "]";
            filter += "[" + String(index + 2) + ":a]" + audioFilter(stem.track, stem.levelDb) + pad + ";";
            mix += pad;
            arguments.addArray({ "-i", stem.file.getFullPathName() });
        }
        filter += mix + "amix=inputs=" + String(stems.size() + 1)
            + ":duration=first:normalize=0,alimiter=limit=0.98:level=0:latency=1[mix]";
        arguments.addArray({ "-filter_complex_threads", "1", "-filter_complex", filter });
        audioStream = "[mix]";
    }
    else
        arguments.addArray({ "-af", audioFilter(TakeTrack::processed) });
    if (length != frames || offset != 0.0)
        arguments.addArray({ "-t", String(duration, 9) });
    arguments.addArray({ "-map", "0:v:0", "-map", audioStream });
    addOriginalVideoEncoding(arguments, length != frames, videoOffsetFilter(offset));
    return encodePerformance(arguments, destination, duration, 0, control);
#else
    juce::ignoreUnused(video, audio, destination, rate, frames, control, stems, edit);
    return Result::fail("Performance video export is unavailable on this platform.");
#endif
}
namespace
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
void addEditedInput(juce::StringArray& arguments, const File& source, const TakeEdit& edit,
                    int rate, std::int64_t frames)
{
    const auto seconds = [rate](std::int64_t count) { return String(static_cast<double>(count) / rate, 9); };
    const auto length = edit.endFrame(frames) - edit.start;
    if (edit.start != 0)
        arguments.addArray({ "-ss", seconds(edit.start) });
    arguments.addArray({ "-i", source.getFullPathName() });
    if (length != frames)
        arguments.addArray({ "-t", seconds(length) });
    juce::StringArray filters;
    if (edit.gainDb != 0.0f)
        filters.add("volume=" + String(edit.gainDb, 4) + "dB");
    if (edit.fadeIn != 0)
        filters.add("afade=t=in:d=" + seconds(edit.fadeIn));
    if (edit.fadeOut != 0)
        filters.add("afade=t=out:st=" + seconds(length - edit.fadeOut) + ":d=" + seconds(edit.fadeOut));
    if (!filters.isEmpty())
        arguments.addArray({ "-af", filters.joinIntoString(",") });
}
#endif
}

Result exportVideoDelivery(const File& source, const File& destination, int rate, std::int64_t frames,
                           const VideoDelivery& settings, const ExportControl& control)
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    if (!source.existsAsFile() || !destination.hasFileExtension("mp4") || rate <= 0 || !settings.edit.valid(frames))
        return Result::fail("Choose a saved performance and a new MP4 filename.");
    const auto length = settings.edit.endFrame(frames) - settings.edit.start;
    const auto duration = static_cast<double>(length) / rate;
    const auto offset = settings.edit.videoOffsetMs / 1000.0;
    if (std::abs(offset) >= duration)
        return Result::fail("The video sync adjustment must be shorter than the edited take.");
    const auto sync = videoOffsetFilter(offset);
    juce::StringArray arguments;
    addEditedInput(arguments, source, settings.edit, rate, frames);
    if (offset != 0.0 && length == frames)
        arguments.addArray({ "-t", String(duration, 9) });
    arguments.addArray({ "-map", "0:v:0", "-map", "0:a:0" });
    if (settings.layout == VideoLayout::original)
    {
        addOriginalVideoEncoding(arguments, length != frames, sync);
        const auto unedited = settings.edit.fadeIn == 0 && settings.edit.fadeOut == 0 && settings.edit.gainDb == 0.0f;
        return encodePerformance(arguments, destination, duration, 1, control, unedited && length == frames ? 0 : 192);
    }
    if (!validDeliveryFormat(settings))
        return Result::fail("Choose a supported video delivery format.");
    const auto edge = settings.resolution;
    int width = edge, height = edge;
    switch (settings.layout)
    {
        case VideoLayout::landscape: width = edge * 16 / 9; break;
        case VideoLayout::portrait: height = edge * 16 / 9; break;
        case VideoLayout::square: break;
        default: return Result::fail("Choose a supported video layout.");
    }
    const auto dimensions = String(width) + ":" + String(height);
    const auto filter = (sync.isEmpty() ? String {} : sync + ",") + "scale=" + dimensions + ":force_original_aspect_ratio=increase,crop=" + dimensions
        + ",setsar=1,fps=" + String(settings.frameRate);
    const auto encode = [&](const juce::StringArray& command)
    {
        return encodePerformance(command, destination, duration, 1, control, settings.audioBitrate);
    };
    const auto tryAnotherEncoder = [&](const Result& result)
    {
        if (result.wasOk() || (control.canceled && control.canceled()) || destination.exists())
            return false;
        if (control.progress)
            control.progress(0.0f);
        return true;
    };
    auto softwareFrames = arguments;
    softwareFrames.addArray({ "-filter_threads", "1", "-vf", filter, "-pix_fmt", "yuv420p", "-ar", String(settings.sampleRate) });
    if (settings.preferHardware)
    {
        auto hardware = softwareFrames;
       #if JUCE_MAC
        const auto targetKbps = std::clamp(width * height * settings.frameRate / 9000 * (36 - settings.quality) / 16, 1000, 65000);
        hardware.addArray({ "-c:v", "h264_videotoolbox", "-allow_sw", "0", "-b:v", String(targetKbps) + "k" });
       #else
        hardware.addArray({ "-c:v", "h264_nvenc", "-preset", "p4", "-rc", "vbr", "-cq", String(settings.quality), "-b:v", "0" });
       #endif
        const auto result = encode(hardware);
        if (!tryAnotherEncoder(result))
            return result;
       #if JUCE_LINUX
        // The resize, crop, and frame-rate filters run in software. Upload their NV12 result to the selected render node.
        for (const auto& device : File("/dev/dri").findChildFiles(File::findFiles, false, "renderD*"))
        {
            const auto number = device.getFileName().substring(7);
            if (number.isEmpty() || !number.containsOnly("0123456789"))
                continue;
            juce::StringArray vaapi { "-vaapi_device", device.getFullPathName() };
            vaapi.addArray(arguments);
            vaapi.addArray({ "-filter_threads", "1", "-vf", filter + ",format=nv12,hwupload", "-ar", String(settings.sampleRate),
                             "-c:v", "h264_vaapi", "-rc_mode", "CQP", "-qp", String(settings.quality) });
            const auto vaapiResult = encode(vaapi);
            if (!tryAnotherEncoder(vaapiResult))
                return vaapiResult;
        }
       #endif
    }
    softwareFrames.addArray({ "-c:v", "libx264", "-crf", String(settings.quality), "-preset", "veryfast", "-threads", "2" });
    return encode(softwareFrames);
#else
    juce::ignoreUnused(source, destination, rate, frames, settings, control);
    return Result::fail("Performance video export is unavailable on this platform.");
#endif
}

Result encodeTakeMp3(const File& source, const File& output, const TakeEdit& edit, int rate, std::int64_t frames,
                     const ExportControl& control)
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    const auto canceled = [&] { return control.canceled && control.canceled(); };
    if (canceled())
        return Result::fail("Export canceled.");
    if (rate <= 0 || !edit.valid(frames))
        return Result::fail("The take's edit is outside the original recording.");
    const auto durationUs = (edit.endFrame(frames) - edit.start) * 1000000.0 / rate;
    const juce::TemporaryFile log(".log"), progress(".progress");
    juce::StringArray arguments { "-progress", progress.getFile().getFullPathName(), "-stats_period", "0.25" };
    addEditedInput(arguments, source, edit, rate, frames);
    arguments.addArray({ "-map", "0:a:0", "-c:a", "libmp3lame", "-q:a", "2", "-f", "mp3", output.getFullPathName() });
    Ffmpeg encoder;
    if (const auto started = encoder.start(arguments, log.getFile()); started.failed())
        return started;
    while (encoder.running())
    {
        if (canceled())
            return Result::fail("Export canceled.");
        if (control.progress)
            control.progress(static_cast<float>(std::clamp(readProgress(progress.getFile(), "out_time_us=") / durationUs, 0.0, 0.99)));
        std::this_thread::sleep_for(milliseconds(50));
    }
    if (canceled())
        return Result::fail("Export canceled.");
    return encoder.succeeded() ? Result::ok() : Result::fail("Could not encode MP3. " + failureDetail(log.getFile()));
#else
    juce::ignoreUnused(source, output, edit, rate, frames, control);
    return Result::fail("MP3 export is unavailable on this platform.");
#endif
}

std::vector<juce::Image> makeTakeThumbnails(const File& video, double duration, const std::function<bool()>& canceled)
{
    std::vector<juce::Image> images;
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    if (!video.existsAsFile() || !std::isfinite(duration) || duration <= 0.0)
        return images;
    constexpr int count = 6;
    for (int index = 0; index < count; ++index)
    {
        if (canceled && canceled())
            return {};
        const juce::TemporaryFile log(".log"), thumbnail(".jpg");
        const auto time = duration * (index + 0.5) / count;
        const juce::StringArray arguments { "-ss", String(time, 6), "-threads", "1", "-i", video.getFullPathName(),
            "-map", "0:v:0", "-an", "-frames:v", "1", "-vf", "scale=128:72:force_original_aspect_ratio=decrease",
            "-filter_threads", "1", "-threads", "1", "-f", "image2", "-update", "1", thumbnail.getFile().getFullPathName() };
        Ffmpeg decoder;
        if (decoder.start(arguments, log.getFile()).failed())
            break;
        const auto deadline = steady_clock::now() + seconds(2);
        while (decoder.running() && steady_clock::now() < deadline)
        {
            if (canceled && canceled())
                return {};
            std::this_thread::sleep_for(milliseconds(20));
        }
        if (!decoder.running() && decoder.succeeded() && thumbnail.getFile().getSize() <= 256 * 1024)
            images.push_back(juce::ImageFileFormat::loadFrom(thumbnail.getFile()));
        else
            images.emplace_back();
    }
#else
    juce::ignoreUnused(video, duration, canceled);
#endif
    return images;
}

juce::Image decodeTakePreviewSecond(const File& video, int startSecond, const std::function<bool()>& canceled)
{
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    if (startSecond < 0 || !video.existsAsFile() || (canceled && canceled()))
        return {};
    const juce::TemporaryFile log(".log"), preview(".jpg");
    const auto size = String(takePreviewWidth) + ":" + String(takePreviewHeight);
    const auto filter = "fps=" + String(takePreviewFps) + ":start_time=0,scale=" + size
        + ":force_original_aspect_ratio=decrease,pad=" + size + ":(ow-iw)/2:(oh-ih)/2,tile=4x3";
    const juce::StringArray args { "-ss", String(startSecond), "-threads", "1", "-i", video.getFullPathName(),
        "-map", "0:v:0", "-an", "-filter_threads", "1", "-vf", filter, "-frames:v", "1", "-threads", "1",
        "-f", "image2", "-update", "1", preview.getFile().getFullPathName() };
    Ffmpeg decoder;
    if (decoder.start(args, log.getFile()).failed())
        return {};
    const auto deadline = steady_clock::now() + seconds(3);
    while (decoder.running() && steady_clock::now() < deadline)
    {
        if (canceled && canceled())
            return {};
        std::this_thread::sleep_for(milliseconds(15));
    }
    if (!decoder.running() && decoder.succeeded() && preview.getFile().getSize() <= 512 * 1024)
        return juce::ImageFileFormat::loadFrom(preview.getFile());
#else
    juce::ignoreUnused(video, startSecond, canceled);
#endif
    return {};
}
} // namespace cyfrin
