#include "features/practice/PracticeSessionFile.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr auto format = "cyfrin-practice";
constexpr int version = 1;
constexpr juce::int64 maximumFileSize = 64 * 1024;

bool readNumber(const juce::var& value, double& number)
{
    if (!value.isInt() && !value.isInt64() && !value.isDouble())
        return false;
    number = static_cast<double>(value);
    return std::isfinite(number);
}

bool readLoopPoint(const juce::DynamicObject& object, const char* key, std::optional<double>& point)
{
    if (!object.hasProperty(key))
        return false;
    const auto& value = object.getProperty(key);
    if (value.isVoid())
    {
        point.reset();
        return true;
    }
    double number = 0.0;
    if (!readNumber(value, number))
        return false;
    point = number;
    return true;
}

bool validMonitorLevel(double level) noexcept
{
    return level >= PracticeSession::minimumMonitorLevel && level <= PracticeSession::maximumMonitorLevel;
}
} // namespace

juce::Result writePracticeSession(const juce::File& file, const PracticeSession::SessionSettings& settings)
{
    if (settings.backingTrack == juce::File {})
        return juce::Result::fail("Import a backing track before saving a practice session.");

    juce::DynamicObject::Ptr object = new juce::DynamicObject;
    object->setProperty("format", format);
    object->setProperty("version", version);
    auto trackPath = settings.backingTrack.getRelativePathFrom(file.getParentDirectory());
   #if JUCE_WINDOWS
    trackPath = trackPath.replaceCharacter('\\', '/');
   #endif
    object->setProperty("track", trackPath);
    object->setProperty("positionSeconds", settings.position);
    object->setProperty("loopStartSeconds", settings.loop.a ? juce::var(*settings.loop.a) : juce::var {});
    object->setProperty("loopEndSeconds", settings.loop.b ? juce::var(*settings.loop.b) : juce::var {});
    object->setProperty("loopEnabled", settings.loop.enabled);
    object->setProperty("speed", static_cast<double>(settings.playback.speed));
    object->setProperty("transposeSemitones", static_cast<int>(settings.playback.semitones));
    object->setProperty("keepPitch", settings.playback.keepPitch);
    object->setProperty("backingLevelDb", static_cast<double>(settings.backingLevel));
    object->setProperty("guitarLevelDb", static_cast<double>(settings.guitarLevel));
    const auto json = juce::JSON::toString(juce::var(object.get()));
    return file.replaceWithText(json) ? juce::Result::ok()
        : juce::Result::fail("Could not save the practice session. " + file.getFullPathName());
}

juce::Result readPracticeSession(const juce::File& file, PracticeSession::SessionSettings& settings)
{
    const auto size = file.getSize();
    if (size <= 0 || size > maximumFileSize)
        return juce::Result::fail("Choose a valid Cyfrin Tone practice session.");
    juce::var root;
    if (juce::JSON::parse(file.loadFileAsString(), root).failed() || root.getDynamicObject() == nullptr)
        return juce::Result::fail("Could not read this practice session.");
    const auto& object = *root.getDynamicObject();
    const auto& savedVersion = object.getProperty("version");
    if (object.getProperty("format").toString() != format)
        return juce::Result::fail("Choose a Cyfrin Tone practice session.");
    if (!savedVersion.isInt() || static_cast<int>(savedVersion) != version)
        return juce::Result::fail("This practice session uses an unsupported file version.");

    PracticeSession::SessionSettings next;
    const auto& track = object.getProperty("track");
    const auto& loopEnabled = object.getProperty("loopEnabled");
    const auto& keepPitch = object.getProperty("keepPitch");
    double speed = 0.0, transpose = 0.0, backing = 0.0, guitar = 0.0;
    if (!track.isString() || track.toString().isEmpty() || !loopEnabled.isBool() || !keepPitch.isBool()
        || !readNumber(object.getProperty("positionSeconds"), next.position)
        || !readLoopPoint(object, "loopStartSeconds", next.loop.a) || !readLoopPoint(object, "loopEndSeconds", next.loop.b)
        || !readNumber(object.getProperty("speed"), speed) || speed < AudioFilePlayer::minimumSpeed || speed > AudioFilePlayer::maximumSpeed
        || !readNumber(object.getProperty("transposeSemitones"), transpose) || transpose != std::trunc(transpose)
        || transpose < AudioFilePlayer::minimumTranspose || transpose > AudioFilePlayer::maximumTranspose
        || !readNumber(object.getProperty("backingLevelDb"), backing) || !validMonitorLevel(backing)
        || !readNumber(object.getProperty("guitarLevelDb"), guitar) || !validMonitorLevel(guitar))
        return juce::Result::fail("This practice session has invalid or missing settings.");

    next.backingTrack = file.getParentDirectory().getChildFile(track.toString());
    next.loop.enabled = static_cast<bool>(loopEnabled);
    next.playback = { static_cast<float>(speed), static_cast<std::int16_t>(transpose), static_cast<bool>(keepPitch) };
    next.backingLevel = static_cast<float>(backing);
    next.guitarLevel = static_cast<float>(guitar);
    settings = std::move(next);
    return juce::Result::ok();
}
} // namespace cyfrin
