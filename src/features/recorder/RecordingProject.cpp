#include "features/recorder/RecordingProject.h"

#include "features/recorder/ProjectMasterEffects.h"
#include "features/recorder/TakeEdit.h"
#include "infrastructure/devices/AudioFileWriter.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

namespace cyfrin
{
namespace
{
constexpr int blockSize = 2048;
constexpr int maximumDiscardedTakes = 8192;

/// Accept a single legal path component for all supported desktop platforms.
bool safeName(const juce::String& name)
{
    return name.isNotEmpty() && name != "." && name != ".." && name.length() <= 180
        && !name.containsAnyOf("/\\:") && name == juce::File::createLegalFileName(name);
}

bool validGain(float gain)
{
    return std::isfinite(gain) && gain >= -60.0f && gain <= 12.0f;
}

/// Limit references to ordinary files below the asset areas, rejecting redirects at every level.
bool assetPath(const juce::String& relative, bool rig = false)
{
    const auto parts = juce::StringArray::fromTokens(relative, "/", {});
    const auto layout = (parts.size() == 2 && parts[0] == "audio")
                     || (parts.size() == 3 && parts[0] == "takes");
    if (!layout || !std::all_of(parts.begin(), parts.end(), safeName))
        return false;
    return rig ? parts[0] == "takes" && (parts[2] == "Rig.ct" || parts[2] == "Second Rig.ct")
               : (parts[parts.size() - 1].endsWithIgnoreCase(".wav"));
}

bool validId(const juce::String& value)
{
    return value.length() == 32 && value.containsOnly("0123456789abcdef");
}

juce::var makeObject(std::initializer_list<std::pair<const char*, juce::var>> fields)
{
    auto object = std::make_unique<juce::DynamicObject>();
    for (const auto& [field, value] : fields)
        object->setProperty(field, value);
    return juce::var(object.release());
}

juce::var serializeClip(const ProjectClip& clip)
{
    return makeObject({ { "id", clip.id }, { "asset", clip.asset }, { "take", clip.take },
        { "start", juce::int64(clip.start) }, { "offset", juce::int64(clip.offset) },
        { "length", juce::int64(clip.length) }, { "fadeIn", juce::int64(clip.fadeIn) },
        { "fadeOut", juce::int64(clip.fadeOut) }, { "gainDb", double(clip.gainDb) }, { "name", clip.name },
        { "mute", clip.mute }, { "pass", clip.pass }, { "takeNumber", clip.takeNumber } });
}

/// Require exact JSON field types before converting external values to samples or mixer controls.
bool hasFields(const juce::var& value, std::initializer_list<const char*> strings,
               std::initializer_list<const char*> integers, std::initializer_list<const char*> numbers)
{
    const auto* object = value.getDynamicObject();
    if (object == nullptr)
        return false;
    const auto all = [object](auto keys, auto test)
    {
        return std::all_of(keys.begin(), keys.end(), [&](const auto* key) { return test(object->getProperty(key)); });
    };
    return all(strings, [](const auto& field) { return field.isString(); })
        && all(integers, [](const auto& field) { return field.isInt() || field.isInt64(); })
        && all(numbers, [](const auto& field) { return field.isDouble() || field.isInt() || field.isInt64(); });
}

std::int64_t integer(const juce::var& data, const char* key)
{
    return static_cast<juce::int64>(data[key]);
}

/// Feeds the offline resampler while retaining decoder errors for the import job.
class ImportSource final : public juce::AudioSource
{
public:
    explicit ImportSource(juce::AudioFormatReader& input) : reader(input) {}
    void prepareToPlay(int, double) override { position = 0; }
    void releaseResources() override {}

    void getNextAudioBlock(const juce::AudioSourceChannelInfo& block) override
    {
        succeeded &= reader.read(block.buffer, block.startSample, block.numSamples, position, true, reader.numChannels == 2);
        position += block.numSamples;
    }

    bool succeeded = true;

private:
    juce::AudioFormatReader& reader;
    juce::int64 position = 0;
};

/// Reads clip audio for either the offline stereo render or the live pre-fader tracks.
class ProjectAudioReader final : public juce::AudioFormatReader
{
public:
    ProjectAudioReader(const RecordingProject& project, std::int64_t minimumFrames, bool separateTracks)
        : juce::AudioFormatReader(nullptr, "Cyfrin project"), byTrack(separateTracks)
    {
        sampleRate = project.sampleRate;
        lengthInSamples = std::max(project.end(), minimumFrames);
        numChannels = byTrack ? std::max(1u, static_cast<unsigned>(project.tracks.size())) * ProjectTrackGains::sourceChannels : 2u;
        bitsPerSample = 32;
        usesFloatingPointData = true;
    }

    /// Open each source once. Pre-fader streaming includes muted tracks so they can be unmuted while playing.
    juce::Result initialize(const RecordingProject& project)
    {
        const auto mix = projectMixGains(project.mixSettings());
        for (std::size_t index = 0; index < project.tracks.size(); ++index)
        {
            const auto& track = project.tracks[index];
            const auto& gains = mix.tracks[index];
            for (const auto& clip : track.clips)
            {
                if (!project.isActive(clip))
                    continue;
                auto& reader = sources[clip.asset];
                if (!reader)
                    reader = AudioFilePlayer::openReader(project.resolveAsset(clip.asset));
                if (!reader || reader->sampleRate != sampleRate || reader->numChannels < 1 || reader->numChannels > 2
                    || clip.offset + clip.length > reader->lengthInSamples)
                    return juce::Result::fail("Missing or incompatible project audio: " + clip.asset);

                if (clip.mute)
                    continue;

                const auto gain = juce::Decibels::decibelsToGain(clip.gainDb, -100.0f);
                const auto mono = reader->numChannels == 1;
                if (byTrack)
                {
                    const auto base = static_cast<int>(index) * ProjectTrackGains::sourceChannels;
                    regions.push_back({ clip, reader.get(), mono ? base : base + 1, mono ? -1 : base + 2, gain, gain });
                }
                else
                {
                    const auto left = mix.master * (mono ? gains.monoLeft : gains.stereoLeft);
                    const auto right = mix.master * (mono ? gains.monoRight : gains.stereoRight);
                    if (left != 0.0f || right != 0.0f)
                        regions.push_back({ clip, reader.get(), 0, 1, gain * left, gain * right });
                }
            }
        }
        return juce::Result::ok();
    }

    /// Decode a bounded span. An offline render applies project mix gains while the live worker applies only clip edits.
    bool readSamples(int* const* dest, int channels, int destinationStart, juce::int64 position, int frames) override
    {
        for (int channel = 0; channel < channels; ++channel)
            if (dest[channel])
                juce::FloatVectorOperations::clear(reinterpret_cast<float*>(dest[channel]) + destinationStart, frames);

        const auto outputChannel = [&](int channel, int offset) -> float*
        {
            return channel >= 0 && channel < channels && dest[channel] ? reinterpret_cast<float*>(dest[channel]) + offset : nullptr;
        };
        for (int begin = 0; begin < frames; begin += blockSize)
        {
            const auto first = position + begin;
            const auto last = first + std::min(blockSize, frames - begin);
            for (const auto& region : regions)
            {
                const auto& clip = region.clip;
                const auto lo = std::max<std::int64_t>(first, clip.start);
                const auto hi = std::min<std::int64_t>(last, clip.start + clip.length);
                if (hi <= lo)
                    continue;

                const auto count = static_cast<int>(hi - lo);
                if (!region.reader->read(&scratch, 0, count, clip.offset + lo - clip.start, true, true))
                    return false;
                const auto* left = scratch.getReadPointer(0);
                const auto* right = scratch.getReadPointer(region.reader->numChannels == 1 ? 0 : 1);
                const auto offset = destinationStart + begin + static_cast<int>(lo - first);
                auto* outL = outputChannel(region.leftChannel, offset);
                auto* outR = outputChannel(region.rightChannel, offset);
                TakeEdit envelope;
                envelope.fadeIn = clip.fadeIn;
                envelope.fadeOut = clip.fadeOut;
                for (int i = 0; i < count; ++i)
                {
                    const auto fade = envelope.fadeGain(lo - clip.start + i, clip.length);
                    if (outL && std::isfinite(left[i]))
                        outL[i] += left[i] * region.leftGain * fade;
                    if (outR && std::isfinite(right[i]))
                        outR[i] += right[i] * region.rightGain * fade;
                }
            }
        }
        return true;
    }

private:
    /// The reader points into the owning source map. A negative right channel denotes a mono lane.
    struct Region
    {
        ProjectClip clip;
        juce::AudioFormatReader* reader;
        int leftChannel, rightChannel;
        float leftGain, rightGain;
    };
    std::map<juce::String, std::unique_ptr<juce::AudioFormatReader>> sources;
    std::vector<Region> regions;
    juce::AudioBuffer<float> scratch { 2, blockSize };
    bool byTrack;
};

/// Validate source limits before opening either layout. Called outside the audio callback.
std::unique_ptr<juce::AudioFormatReader> openProjectAudio(const RecordingProject& project, juce::Result& status,
                                                         std::int64_t minimumFrames, bool separateTracks)
{
    status = project.validate();
    if (status.failed())
        return {};
    if (minimumFrames < 0 || minimumFrames > std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds)
    {
        status = juce::Result::fail("The requested playback range is outside the project.");
        return {};
    }
    auto reader = std::make_unique<ProjectAudioReader>(project, minimumFrames, separateTracks);
    status = reader->initialize(project);
    if (status.failed())
        return {};
    return reader;
}
} // namespace

ProjectMixGains projectMixGains(const ProjectMixSettings& mix) noexcept
{
    ProjectMixGains result;
    const auto count = std::clamp(mix.trackCount, 0, ProjectMixSettings::maximumTracks);
    const auto solo = std::any_of(mix.tracks.begin(), mix.tracks.begin() + count, [](const auto& track) { return track.solo; })
        || std::any_of(mix.groups.begin(), mix.groups.end(), [](const auto& group) { return group.solo; });
    result.master = mix.masterMute ? 0.0f : juce::Decibels::decibelsToGain(mix.masterGainDb, -100.0f);
    result.masterProtection = mix.masterProtection;
    for (int i = 0; i < count; ++i)
    {
        const auto& track = mix.tracks[static_cast<std::size_t>(i)];
        const auto route = mix.outputGroups[static_cast<std::size_t>(i)];
        const auto group = route > 0 && route <= ProjectGroupMix::count ? mix.groups[static_cast<std::size_t>(route - 1)] : ProjectGroupMix {};
        if (track.mute || group.mute || (solo && !track.solo && !group.solo))
            continue;
        const auto gain = juce::Decibels::decibelsToGain(track.gainDb, -100.0f);
        // Subgroup balance distributes over the stereo sum, so its fader can be applied to each contributing lane.
        const auto groupGain = juce::Decibels::decibelsToGain(group.gainDb, -100.0f);
        const auto left = gain * groupGain * (1.0f - std::max(0.0f, group.balance));
        const auto right = gain * groupGain * (1.0f + std::min(0.0f, group.balance));
        // Mono uses a quarter-circle equal-power law. Stereo balance only attenuates the opposite side.
        const auto angle = (track.pan + 1.0f) * juce::MathConstants<float>::pi / 4.0f;
        result.tracks[static_cast<std::size_t>(i)] = { left * std::max(0.0f, std::cos(angle)), right * std::sin(angle),
            left * (1.0f - std::max(0.0f, track.pan)), right * (1.0f + std::min(0.0f, track.pan)) };
    }
    return result;
}

ProjectMixSettings RecordingProject::mixSettings() const noexcept
{
    ProjectMixSettings mix;
    mix.masterGainDb = masterGainDb;
    mix.masterMute = masterMute;
    mix.masterProtection = masterProtection;
    mix.tempo = tempo;
    mix.meter = meter;
    mix.groups = groups;
    mix.trackCount = static_cast<int>(std::min(tracks.size(), mix.tracks.size()));
    for (int i = 0; i < mix.trackCount; ++i)
    {
        const auto index = static_cast<std::size_t>(i);
        const auto& track = tracks[index];
        mix.tracks[index] = { track.gainDb, track.pan, track.mute, track.solo };
        mix.outputGroups[index] = track.outputGroup;
    }
    return mix;
}

ProjectInputMonitorMix RecordingProject::inputMonitorMix(std::span<const int> armed) const noexcept
{
    auto settings = mixSettings();
    settings.outputGroups.fill(0);
    settings.groups.fill({});
    const auto channels = projectMixGains(settings);
    ProjectInputMonitorMix input;
    for (const auto index : armed)
    {
        if (index < 0 || index >= settings.trackCount)
            continue;
        const auto lane = static_cast<std::size_t>(index);
        const auto& track = tracks[lane];
        const auto range = track.inputRange();
        if (!isProjectInputTrack(track.role) || !range.available(maximumRecorderInputs))
            continue;
        if (!input.active)
        {
            input.active = true;
            input.gains = {};
        }
        const auto& gain = channels.tracks[lane];
        if (isProjectRigTrack(track.role))
        {
            const auto first = input.rigInput < 0;
            if (first)
                input.rigInput = range.first;
            else
                input.secondRigInput = range.first;
            if (track.monitorsInput())
                input.gains[first ? ProjectInputMonitorMix::rig : ProjectInputMonitorMix::secondRig] = { gain.stereoLeft, gain.stereoRight };
        }
        else if (track.monitorsInput())
        {
            const auto first = static_cast<std::size_t>(ProjectInputMonitorMix::inputOne + range.first);
            if (range.channels == 2)
            {
                input.gains[first] = { gain.stereoLeft, 0.0f };
                input.gains[first + 1] = { 0.0f, gain.stereoRight };
            }
            else
                input.gains[first] = { gain.monoLeft, gain.monoRight };
        }
    }
    return input;
}

std::int64_t RecordingProject::end() const noexcept
{
    std::int64_t result = 0;
    for (const auto& track : tracks)
        for (const auto& clip : track.clips)
            result = std::max(result, clip.start + clip.length);
    return result;
}

std::int64_t RecordingProject::punchPreRollStart() const noexcept
{
    const auto leadIn = static_cast<std::int64_t>(std::llround(punchPreRollBars * meter.barSeconds(tempo) * sampleRate));
    return std::max<std::int64_t>(0, loop.start - leadIn);
}

double RecordingProject::gridStepFrames() const noexcept
{
    using Grid = ProjectTimelineSettings::Grid;
    const auto beat = sampleRate * 60.0 / tempo;
    switch (timeline.grid)
    {
        case Grid::bar: return meter.barSeconds(tempo) * sampleRate;
        case Grid::quarter: return beat;
        case Grid::eighth: return 0.5 * beat;
        case Grid::sixteenth: return 0.25 * beat;
        case Grid::seconds: return sampleRate;
    }
    return sampleRate;
}

std::int64_t RecordingProject::snapFrame(std::int64_t frame, std::int64_t tolerance, const juce::String& movingClip) const
{
    auto closest = frame;
    auto distance = std::numeric_limits<std::int64_t>::max();
    const auto consider = [&](std::int64_t target, std::int64_t maxDistance)
    {
        const auto delta = std::abs(frame - target);
        if (delta <= maxDistance && delta < distance)
        {
            distance = delta;
            closest = target;
        }
    };
    if (timeline.snapMarkers)
        for (const auto& marker : markers)
            consider(marker.position, tolerance);
    if (timeline.snapClips)
        for (const auto& track : tracks)
            for (const auto& clip : track.clips)
                if (clip.id != movingClip && isActive(clip))
                {
                    consider(clip.start, tolerance);
                    consider(clip.start + clip.length, tolerance);
                }
    if (timeline.snapGrid)
    {
        const auto step = gridStepFrames();
        // Round once from the grid origin. Adding a rounded beat length would drift at fractional BPM.
        const auto target = std::llround(std::round(static_cast<double>(frame) / step) * step);
        consider(target, std::numeric_limits<std::int64_t>::max());
    }
    return closest;
}

bool RecordingProject::isActive(const ProjectClip& clip) const
{
    if (clip.pass == 0)
        return true;
    const auto active = activePasses.find(clip.take);
    return active != activePasses.end() && active->second == clip.pass;
}

std::vector<int> RecordingProject::passesFor(const juce::String& recording) const
{
    std::set<int> numbers;
    for (const auto& track : tracks)
        for (const auto& clip : track.clips)
            if (clip.take == recording && clip.pass > 0)
                numbers.insert(clip.pass);
    return { numbers.begin(), numbers.end() };
}

bool RecordingProject::selectPass(const juce::String& recording, int pass)
{
    const auto numbers = passesFor(recording);
    if (std::binary_search(numbers.begin(), numbers.end(), pass))
    {
        activePasses[recording] = pass;
        return true;
    }
    return false;
}

void RecordingProject::repairLoopPassSelection(const juce::String& take)
{
    const auto active = activePasses.find(take);
    if (active == activePasses.end())
        return;
    const auto remaining = passesFor(take);
    if (remaining.empty())
        activePasses.erase(active);
    else if (!std::binary_search(remaining.begin(), remaining.end(), active->second))
        active->second = remaining.back();
}

bool RecordingProject::renameTake(const juce::String& take, juce::String name)
{
    name = name.trim();
    if (!validId(take) || name.isEmpty() || name.length() > 80)
        return false;
    bool found = false;
    for (auto& track : tracks)
        for (auto& clip : track.clips)
            if (clip.take == take)
            {
                const auto suffix = clip.pass > 0 ? "Pass " + juce::String(clip.pass)
                    : clip.asset.fromLastOccurrenceOf("/", false, false).upToLastOccurrenceOf(".", false, false);
                clip.name = (name + " | " + suffix).substring(0, 100);
                found = true;
            }
    return found;
}

juce::String RecordingProject::duplicateTake(juce::String take)
{
    if (!validId(take))
        return {};
    const auto limit = std::int64_t(sampleRate) * maximumSeconds;
    auto first = limit;
    std::int64_t last = 0;
    std::size_t clips = 0, linked = 0;
    for (const auto& track : tracks)
        for (const auto& clip : track.clips)
        {
            ++clips;
            if (clip.take == take)
            {
                if (track.takeCount >= 1000000)
                    return {};
                ++linked;
                first = std::min(first, clip.start);
                last = std::max(last, clip.start + clip.length);
            }
        }
    if (linked == 0 || clips + linked > maximumClips || last - first > limit - last)
        return {};
    const auto copyId = juce::Uuid().toString();
    if (const auto pass = activePasses.find(take); pass != activePasses.end())
        activePasses[copyId] = pass->second;
    for (auto& track : tracks)
    {
        std::vector<ProjectClip> copies;
        for (const auto& clip : track.clips)
            if (clip.take == take)
            {
                auto copy = clip;
                copy.id = juce::Uuid().toString();
                copy.take = copyId;
                copy.takeNumber = track.takeCount + 1;
                copy.start += last - first;
                copy.name = ("Copy " + juce::String(copy.takeNumber) + " | " + clip.name).substring(0, 100);
                copies.push_back(std::move(copy));
            }
        if (!copies.empty())
        {
            ++track.takeCount;
            track.clips.insert(track.clips.end(), std::make_move_iterator(copies.begin()), std::make_move_iterator(copies.end()));
        }
    }
    return copyId;
}

bool RecordingProject::removeTake(juce::String take)
{
    if (!validId(take) || discardedTakes.size() >= maximumDiscardedTakes)
        return false;
    std::size_t removed = 0;
    for (auto& track : tracks)
        removed += std::erase_if(track.clips, [&](const auto& clip) { return clip.take == take; });
    if (removed == 0)
        return false;
    activePasses.erase(take);
    discardedTakes.addIfNotAlreadyThere(take);
    return true;
}

bool RecordingProject::removeTrack(const juce::String& trackId)
{
    const auto removedLane = std::ranges::find(tracks, trackId, &ProjectTrack::id);
    if (removedLane == tracks.end())
        return false;

    std::set<juce::String> affectedTakes;
    for (const auto& clip : removedLane->clips)
        if (clip.take.isNotEmpty())
            affectedTakes.insert(clip.take);

    // Keep journals suppressed when their last placed clip is intentionally removed.
    auto lostTakes = affectedTakes;
    for (auto lane = tracks.begin(); lane != tracks.end() && !lostTakes.empty(); ++lane)
        if (lane != removedLane)
            for (const auto& clip : lane->clips)
                lostTakes.erase(clip.take);
    if (lostTakes.size() + static_cast<std::size_t>(discardedTakes.size()) > maximumDiscardedTakes)
        return false;

    const auto removedId = removedLane->id;
    tracks.erase(removedLane);
    for (auto& lane : tracks)
        if (lane.linkedTrack == removedId)
            lane.linkedTrack.clear();
    for (const auto& take : affectedTakes)
        repairLoopPassSelection(take);
    for (const auto& take : lostTakes)
        discardedTakes.add(take);
    if (loopEnabled && loop.end > end())
        loopEnabled = false;
    return true;
}

juce::File RecordingProject::resolveAsset(const juce::String& relative) const
{
    if (!assetPath(relative, relative.endsWith("Rig.ct")))
        return {};
    auto current = folder;
    for (const auto& part : juce::StringArray::fromTokens(relative, "/", {}))
    {
        current = current.getChildFile(part);
        if (current.isSymbolicLink())
            return {};
    }
    return current.existsAsFile() ? current : juce::File {};
}

juce::Result RecordingProject::validate() const
{
    if (!std::isfinite(masterProtection.ceilingDb)
        || masterProtection.ceilingDb < ProjectMasterProtection::minimumCeilingDb
        || masterProtection.ceilingDb > ProjectMasterProtection::maximumCeilingDb)
        return juce::Result::fail("Set the master limiter ceiling between -24 and -0.1 dBFS.");
    const auto validCutoff = [](float hz, float low, float high) { return hz == 0.0f || (hz >= low && hz <= high); };
    if (!validCutoff(masterProtection.lowCutHz, 20.0f, 400.0f)
        || !validCutoff(masterProtection.highCutHz, 2000.0f, 20000.0f))
        return juce::Result::fail("Choose Off or a supported master filter cutoff.");
    if (static_cast<unsigned>(timeline.grid) > static_cast<unsigned>(ProjectTimelineSettings::Grid::sixteenth))
        return juce::Result::fail("Invalid timeline grid subdivision.");
    if (timeline.laneHeight < ProjectTimelineSettings::minimumLaneHeight || timeline.laneHeight > ProjectTimelineSettings::maximumLaneHeight
        || (timeline.waveformScale != 1 && timeline.waveformScale != 2 && timeline.waveformScale != 4))
        return juce::Result::fail("Invalid project timeline display settings.");
    if (std::any_of(groups.begin(), groups.end(), [](const auto& group)
        { return !validGain(group.gainDb) || !std::isfinite(group.balance) || std::abs(group.balance) > 1.0f; }))
        return juce::Result::fail("Invalid group gain or balance.");
    if ((sampleRate != 44100 && sampleRate != 48000 && sampleRate != 88200 && sampleRate != 96000)
        || trackLimit < 1 || trackLimit > maximumTrackLimit || tracks.size() > static_cast<std::size_t>(trackLimit)
        || !std::isfinite(tempo) || tempo < minimumTempo || tempo > maximumTempo || !meter.valid()
        || countInBars < 0 || countInBars > maximumCountInBars
        || punchPreRollBars < 0 || punchPreRollBars > maximumPunchPreRollBars
        || recordingOffset < -sampleRate || recordingOffset > sampleRate
        || (captureBits != 24 && captureBits != 32)
        || !validId(id) || name.isEmpty() || name.length() > 100 || !validGain(masterGainDb))
        return juce::Result::fail("Invalid project settings or track limit.");

    std::set<juce::String> trackIds, clipIds, sources, markerIds;
    std::set<juce::String> removed;
    for (const auto& take : discardedTakes)
        if (!validId(take) || !removed.insert(take).second || removed.size() > maximumDiscardedTakes || activePasses.contains(take))
            return juce::Result::fail("Invalid removed take history.");
    const auto limit = std::int64_t(sampleRate) * maximumSeconds;
    if (markers.size() > 128 || loop.start < 0 || loop.start > limit || loop.end < 0 || loop.end > limit
        || (loopEnabled && (loop.end - loop.start < sampleRate / 20 || loop.end > end())))
        return juce::Result::fail("Invalid marker count or playback loop.");
    for (const auto& marker : markers)
        if (!validId(marker.id) || !markerIds.insert(marker.id).second || marker.name.isEmpty() || marker.name.length() > 100
            || marker.position < 0 || marker.position > limit)
            return juce::Result::fail("Invalid project marker.");

    if (activePasses.size() > maximumClips
        || std::any_of(activePasses.begin(), activePasses.end(), [](const auto& entry)
           { return !validId(entry.first) || entry.second < 1 || entry.second > maximumLoopPasses; }))
        return juce::Result::fail("Invalid loop take selection.");

    for (const auto& track : tracks)
    {
        if (!validId(track.id) || !trackIds.insert(track.id).second || track.name.isEmpty() || track.name.length() > 100
            || int(track.role) < 0 || track.role > ProjectTrackRole::stereoInputs || !validGain(track.gainDb)
            || !std::isfinite(track.pan) || std::abs(track.pan) > 1.0f || (track.rig.isNotEmpty() && !assetPath(track.rig, true))
            || (track.rigPinned && track.rig.isEmpty()) || track.takeCount < 0 || track.takeCount > 1000000
            || track.outputGroup < 0 || track.outputGroup > ProjectGroupMix::count
            || track.colour < 0 || track.colour >= ProjectTimelineSettings::trackColourCount
            || (track.captureRigDI.has_value() && !isProjectRigTrack(track.role))
            || track.inputFirst < -1 || (track.inputFirst >= 0 && (!isProjectInputTrack(track.role)
                || !track.inputRange().available(maximumRecorderInputs))))
            return juce::Result::fail("Invalid project track.");
        for (const auto& clip : track.clips)
        {
            sources.insert(clip.asset);
            if (sources.size() > maximumSources || clip.name.length() > 100 || !validId(clip.id) || !clipIds.insert(clip.id).second || clipIds.size() > maximumClips || !assetPath(clip.asset)
                || (clip.take.isNotEmpty() && (!validId(clip.take) || removed.contains(clip.take))) || clip.pass < 0 || clip.pass > maximumLoopPasses
                || clip.takeNumber < 0 || clip.takeNumber > 1000000 || (clip.takeNumber > 0 && clip.take.isEmpty())
                || (clip.pass > 0 && !activePasses.contains(clip.take)) || clip.start < 0 || clip.offset < 0 || clip.length <= 0
                || clip.length > limit || clip.start > limit - clip.length || clip.offset > limit - clip.length
                || clip.fadeIn < 0 || clip.fadeIn > clip.length || clip.fadeOut < 0 || clip.fadeOut > clip.length
                || !validGain(clip.gainDb))
                return juce::Result::fail("Invalid project clip or arrangement limit.");
        }
    }
    for (const auto& track : tracks)
        if (track.linkedTrack.isNotEmpty() && (track.id == track.linkedTrack || !trackIds.contains(track.linkedTrack)))
            return juce::Result::fail("A linked track is missing.");
    return juce::Result::ok();
}

juce::Result RecordingProject::save() const
{
    if (const auto result = validate(); result.failed())
        return result;
    if (!folder.isDirectory())
        return juce::Result::fail("The project directory is unavailable.");

    juce::Array<juce::var> lanes;
    for (const auto& track : tracks)
    {
        juce::Array<juce::var> clips;
        for (const auto& clip : track.clips)
            clips.add(serializeClip(clip));
        auto lane = makeObject({ { "id", track.id }, { "name", track.name }, { "role", int(track.role) },
            { "linkedTrack", track.linkedTrack }, { "rig", track.rig }, { "gainDb", double(track.gainDb) },
            { "pan", double(track.pan) }, { "mute", track.mute }, { "solo", track.solo },
            { "monitorInput", track.monitorsInput() }, { "rigPinned", track.rigPinned }, { "takeCount", track.takeCount },
            { "outputGroup", track.outputGroup }, { "colour", track.colour }, { "inputFirst", track.inputFirst }, { "clips", juce::var(clips) } });
        if (track.captureRigDI.has_value())
            lane.getDynamicObject()->setProperty("captureRigDI", *track.captureRigDI);
        lanes.add(std::move(lane));
    }
    juce::Array<juce::var> cues;
    for (const auto& marker : markers)
        cues.add(makeObject({ { "id", marker.id }, { "name", marker.name }, { "position", juce::int64(marker.position) } }));
    juce::Array<juce::var> selections;
    for (const auto& [recording, pass] : activePasses)
        selections.add(makeObject({ { "recording", recording }, { "pass", pass } }));
    // Older readers cannot reproduce the mix or musical grid when they ignore these settings.
    const auto hasPinnedRig = std::any_of(tracks.begin(), tracks.end(), [](const auto& track) { return track.rigPinned; });
    const auto usesStereoInputs = std::any_of(tracks.begin(), tracks.end(), [](const auto& track) { return track.role == ProjectTrackRole::stereoInputs; });
    const auto masterFilters = masterProtection.lowCutHz != 0.0f || masterProtection.highCutHz != 0.0f;
    const auto routesGroups = std::any_of(tracks.begin(), tracks.end(), [](const auto& track) { return track.outputGroup > 0; })
        || std::any_of(groups.begin(), groups.end(), [](const auto& group) { return group != ProjectGroupMix {}; });
    juce::Array<juce::var> groupsJson;
    for (const auto& group : groups)
        groupsJson.add(makeObject({ { "gainDb", double(group.gainDb) }, { "balance", double(group.balance) },
            { "mute", group.mute }, { "solo", group.solo } }));
    const auto customInputs = std::any_of(tracks.begin(), tracks.end(), [](const auto& track) { return track.inputFirst >= 0; });
    const auto customCapture = captureBits != 24 || !captureRigDI || !discardedTakes.isEmpty();
    const auto perTrackCapture = std::ranges::any_of(tracks, [](const auto& track) { return track.captureRigDI.has_value(); });
    const auto schema = perTrackCapture ? 8 : customCapture ? 7 : customInputs ? 6 : meter != MusicalMeter {} || countInBars > 2 || hasPinnedRig || usesStereoInputs || masterFilters || routesGroups ? 5
        : masterProtection != ProjectMasterProtection {} ? 4 : masterMute ? 3 : activePasses.empty() ? 1 : 2;
    juce::Array<juce::var> removedTakes;
    for (const auto& take : discardedTakes)
        removedTakes.add(take);
    const auto root = makeObject({ { "schema", schema }, { "id", id }, { "name", name }, { "sampleRate", sampleRate },
        { "trackLimit", trackLimit }, { "recordingOffset", recordingOffset }, { "masterGainDb", double(masterGainDb) },
        { "masterMute", masterMute }, { "masterProtection", makeObject({ { "enabled", masterProtection.enabled },
            { "ceilingDb", double(masterProtection.ceilingDb) }, { "lowCutHz", double(masterProtection.lowCutHz) },
            { "highCutHz", double(masterProtection.highCutHz) } }) },
        { "tracks", juce::var(lanes) }, { "groups", juce::var(groupsJson) },
        { "tempo", tempo }, { "countInBars", countInBars }, { "punchPreRollBars", punchPreRollBars },
        { "meter", makeObject({ { "beats", meter.beats }, { "beatUnit", meter.beatUnit }, { "subdivisions", meter.subdivisions } }) },
        { "markers", juce::var(cues) }, { "loopStart", juce::int64(loop.start) },
        { "loopEnd", juce::int64(loop.end) }, { "loopEnabled", loopEnabled }, { "activePasses", juce::var(selections) },
        { "captureBits", captureBits }, { "captureRigDI", captureRigDI }, { "discardedTakes", juce::var(removedTakes) },
        { "timeline", makeObject({ { "grid", int(timeline.grid) }, { "snapGrid", timeline.snapGrid },
                                     { "snapMarkers", timeline.snapMarkers }, { "snapClips", timeline.snapClips },
            { "laneHeight", timeline.laneHeight }, { "waveformScale", timeline.waveformScale },
            { "musicalClock", timeline.musicalClock } }) } });
    const auto manifest = folder.getChildFile("project.json");
    auto backup = folder.getChildFile("backups").getChildFile("project.previous.json");
    if (manifest.isSymbolicLink() || backup.getParentDirectory().isSymbolicLink() || backup.isSymbolicLink())
        return juce::Result::fail("The project manifest or backup is redirected.");
    RecordingProject previous;
    if (manifest.existsAsFile() && load(manifest, previous).wasOk())
    {
        if (const auto created = backup.getParentDirectory().createDirectory(); created.failed())
            return created;
        juce::TemporaryFile copy(backup);
        if (!manifest.copyFileTo(copy.getFile()) || !copy.overwriteTargetFileWithTemporary())
            return juce::Result::fail("Could not preserve the previous project manifest.");
    }
    juce::TemporaryFile temp(manifest);
    if (!temp.getFile().replaceWithText(juce::JSON::toString(root) + "\n") || !temp.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Could not save project.json.");
    return juce::Result::ok();
}

juce::Result RecordingProject::load(const juce::File& file, RecordingProject& destination)
{
    juce::var root;
    if (!file.existsAsFile() || file.isSymbolicLink() || file.getSize() < 1 || file.getSize() > 4 * 1024 * 1024
        || juce::JSON::parse(file.loadFileAsString(), root).failed()
        || !hasFields(root, { "id", "name" }, { "schema", "sampleRate", "trackLimit", "recordingOffset" }, { "masterGainDb" })
        || integer(root, "schema") < 1 || integer(root, "schema") > 8)
        return juce::Result::fail("Invalid or unsupported project manifest.");
    const auto* lanes = root["tracks"].getArray();
    const auto limit = integer(root, "trackLimit");
    const auto rate = integer(root, "sampleRate");
    const auto offset = integer(root, "recordingOffset");
    if (!lanes || limit < 1 || limit > maximumTrackLimit || lanes->size() > limit || rate < 1 || rate > 96000 || offset < -rate || offset > rate)
        return juce::Result::fail("Invalid track count or sample rate.");

    RecordingProject project;
    project.folder = file.getParentDirectory();
    if (file.getFileName() == "project.previous.json" && project.folder.getFileName() == "backups")
        project.folder = project.folder.getParentDirectory();
    project.id = root["id"].toString();
    project.name = root["name"].toString();
    project.sampleRate = static_cast<int>(rate);
    project.trackLimit = static_cast<int>(limit);
    project.recordingOffset = static_cast<int>(offset);
    if (integer(root, "schema") >= 7)
    {
        const auto bits = integer(root, "captureBits");
        const auto* removed = root["discardedTakes"].getArray();
        if ((bits != 24 && bits != 32) || !root["captureRigDI"].isBool() || !removed || removed->size() > maximumDiscardedTakes)
            return juce::Result::fail("Invalid project capture settings.");
        project.captureBits = static_cast<int>(bits);
        project.captureRigDI = static_cast<bool>(root["captureRigDI"]);
        for (const auto& take : *removed)
        {
            if (!take.isString())
                return juce::Result::fail("Invalid removed take history.");
            project.discardedTakes.add(take.toString());
        }
    }
    project.masterGainDb = static_cast<float>(root["masterGainDb"]);
    if ((integer(root, "schema") >= 3 || root.hasProperty("masterMute")) && !root["masterMute"].isBool())
        return juce::Result::fail("Invalid project master mute.");
    project.masterMute = static_cast<bool>(root["masterMute"]);
    if (root.hasProperty("groups"))
    {
        const auto* groups = root["groups"].getArray();
        if (!groups || groups->size() != ProjectGroupMix::count)
            return juce::Result::fail("Invalid project group count.");
        for (int i = 0; i < groups->size(); ++i)
        {
            const auto& group = groups->getReference(i);
            if (!hasFields(group, {}, {}, { "gainDb", "balance" }) || !group["mute"].isBool() || !group["solo"].isBool())
                return juce::Result::fail("Invalid project group controls.");
            project.groups[static_cast<std::size_t>(i)] = { static_cast<float>(group["gainDb"]), static_cast<float>(group["balance"]),
                static_cast<bool>(group["mute"]), static_cast<bool>(group["solo"]) };
        }
    }
    if (integer(root, "schema") >= 4 || root.hasProperty("masterProtection"))
    {
        const auto protection = root["masterProtection"];
        if (!hasFields(protection, {}, {}, { "ceilingDb" }) || !protection["enabled"].isBool())
            return juce::Result::fail("Invalid project master limiter settings.");
        project.masterProtection = { static_cast<bool>(protection["enabled"]), static_cast<float>(protection["ceilingDb"]) };
        if (protection.hasProperty("lowCutHz") || protection.hasProperty("highCutHz"))
        {
            if (!hasFields(protection, {}, {}, { "lowCutHz", "highCutHz" }))
                return juce::Result::fail("Invalid project master filter settings.");
            project.masterProtection.lowCutHz = static_cast<float>(protection["lowCutHz"]);
            project.masterProtection.highCutHz = static_cast<float>(protection["highCutHz"]);
        }
    }
    if (root.hasProperty("tempo"))
    {
        const auto bars = integer(root, "countInBars");
        if (!hasFields(root, {}, { "countInBars" }, { "tempo" }) || bars < 0 || bars > maximumCountInBars)
            return juce::Result::fail("Invalid count-in settings.");
        project.tempo = static_cast<double>(root["tempo"]);
        project.countInBars = static_cast<int>(bars);
    }
    if (integer(root, "schema") >= 5 || root.hasProperty("meter"))
    {
        const auto meter = root["meter"];
        if (!hasFields(meter, {}, { "beats", "beatUnit", "subdivisions" }, {}))
            return juce::Result::fail("Invalid time signature or metronome subdivision.");
        const auto beats = integer(meter, "beats");
        const auto unit = integer(meter, "beatUnit");
        const auto subdivisions = integer(meter, "subdivisions");
        if (beats < 1 || beats > MusicalMeter::maximumBeatsPerBar || unit < 2 || unit > 16
            || subdivisions < 1 || subdivisions > MusicalMeter::maximumSubdivisions)
            return juce::Result::fail("Invalid time signature or metronome subdivision.");
        project.meter = { static_cast<int>(beats), static_cast<int>(unit), static_cast<int>(subdivisions) };
    }
    // A lead-in setting applies to future punches only. Existing projects default to off.
    if (root.hasProperty("punchPreRollBars"))
    {
        const auto bars = integer(root, "punchPreRollBars");
        if (!hasFields(root, {}, { "punchPreRollBars" }, {}) || bars < 0 || bars > maximumPunchPreRollBars)
            return juce::Result::fail("Invalid punch pre-roll settings.");
        project.punchPreRollBars = static_cast<int>(bars);
    }
    if (root.hasProperty("timeline"))
    {
        const auto settings = root["timeline"];
        const auto grid = integer(settings, "grid");
        if (!hasFields(settings, {}, { "grid" }, {}) || grid < 0
            || grid > static_cast<int>(ProjectTimelineSettings::Grid::sixteenth)
            || !settings["snapGrid"].isBool() || !settings["snapMarkers"].isBool() || !settings["snapClips"].isBool())
            return juce::Result::fail("Invalid timeline grid or snapping settings.");
        project.timeline = { static_cast<ProjectTimelineSettings::Grid>(grid), static_cast<bool>(settings["snapGrid"]),
                             static_cast<bool>(settings["snapMarkers"]), static_cast<bool>(settings["snapClips"]) };
        if (settings.hasProperty("laneHeight"))
        {
            const auto height = integer(settings, "laneHeight");
            if (!hasFields(settings, {}, { "laneHeight" }, {}) || height < ProjectTimelineSettings::minimumLaneHeight
                || height > ProjectTimelineSettings::maximumLaneHeight)
                return juce::Result::fail("Invalid project track height.");
            project.timeline.laneHeight = static_cast<int>(height);
        }
        if (settings.hasProperty("waveformScale"))
        {
            const auto scale = integer(settings, "waveformScale");
            if (!hasFields(settings, {}, { "waveformScale" }, {}) || (scale != 1 && scale != 2 && scale != 4))
                return juce::Result::fail("Invalid project waveform scale.");
            project.timeline.waveformScale = static_cast<int>(scale);
        }
        if (settings.hasProperty("musicalClock"))
        {
            if (!settings["musicalClock"].isBool())
                return juce::Result::fail("Invalid project clock display.");
            project.timeline.musicalClock = static_cast<bool>(settings["musicalClock"]);
        }
    }
    if (root.hasProperty("markers"))
    {
        const auto* cues = root["markers"].getArray();
        if (!cues || cues->size() > 128 || !hasFields(root, {}, { "loopStart", "loopEnd" }, {}) || !root["loopEnabled"].isBool())
            return juce::Result::fail("Invalid marker or loop fields.");
        project.loop = { integer(root, "loopStart"), integer(root, "loopEnd") };
        project.loopEnabled = static_cast<bool>(root["loopEnabled"]);
        for (const auto& cue : *cues)
        {
            if (!hasFields(cue, { "id", "name" }, { "position" }, {}))
                return juce::Result::fail("Invalid marker fields.");
            project.markers.push_back({ cue["id"].toString(), cue["name"].toString(), integer(cue, "position") });
        }
    }
    if (integer(root, "schema") >= 2 && !root.hasProperty("activePasses"))
        return juce::Result::fail("The project is missing its loop take selection.");
    if (root.hasProperty("activePasses"))
    {
        const auto* selections = root["activePasses"].getArray();
        if (!selections || selections->size() > maximumClips)
            return juce::Result::fail("Invalid loop take selections.");
        for (const auto& entry : *selections)
        {
            const auto pass = integer(entry, "pass");
            if (!hasFields(entry, { "recording" }, { "pass" }, {}) || pass < 1 || pass > maximumLoopPasses
                || !project.activePasses.emplace(entry["recording"].toString(), static_cast<int>(pass)).second)
                return juce::Result::fail("Invalid loop take selection.");
        }
    }
    int count = 0;
    for (const auto& lane : *lanes)
    {
        if (!hasFields(lane, { "id", "name", "linkedTrack", "rig" }, { "role" }, { "gainDb", "pan" })
            || !lane["mute"].isBool() || !lane["solo"].isBool())
            return juce::Result::fail("Invalid track fields.");
        const auto* clips = lane["clips"].getArray();
        const auto role = integer(lane, "role");
        const auto maximumRole = integer(root, "schema") >= 5 ? ProjectTrackRole::stereoInputs : ProjectTrackRole::bass;
        if (!clips || role < 0 || role > int(maximumRole) || clips->size() > maximumClips - count)
            return juce::Result::fail("Invalid clip count or track type.");
        count += clips->size();
        ProjectTrack track;
        track.id = lane["id"].toString();
        track.name = lane["name"].toString();
        track.linkedTrack = lane["linkedTrack"].toString();
        track.rig = lane["rig"].toString();
        if (lane.hasProperty("rigPinned") && !lane["rigPinned"].isBool())
            return juce::Result::fail("Invalid track rig assignment.");
        track.rigPinned = static_cast<bool>(lane["rigPinned"]);
        const auto takeCount = integer(lane, "takeCount");
        if (lane.hasProperty("takeCount") && (!hasFields(lane, {}, { "takeCount" }, {}) || takeCount < 0 || takeCount > 1000000))
            return juce::Result::fail("Invalid track take count.");
        track.takeCount = static_cast<int>(takeCount);
        const auto group = integer(lane, "outputGroup");
        if (lane.hasProperty("outputGroup") && (!hasFields(lane, {}, { "outputGroup" }, {}) || group < 0 || group > ProjectGroupMix::count))
            return juce::Result::fail("Invalid track output group.");
        track.outputGroup = static_cast<int>(group);
        const auto colour = integer(lane, "colour");
        if (lane.hasProperty("colour") && (!hasFields(lane, {}, { "colour" }, {}) || colour < 0 || colour >= ProjectTimelineSettings::trackColourCount))
            return juce::Result::fail("Invalid track colour.");
        track.colour = static_cast<int>(colour);
        track.role = static_cast<ProjectTrackRole>(role);
        if (lane.hasProperty("captureRigDI"))
        {
            if (integer(root, "schema") < 8 || !lane["captureRigDI"].isBool() || !isProjectRigTrack(track.role))
                return juce::Result::fail("Invalid track capture mode.");
            track.captureRigDI = static_cast<bool>(lane["captureRigDI"]);
        }
        if (lane.hasProperty("inputFirst"))
        {
            const auto first = integer(lane, "inputFirst");
            if (!hasFields(lane, {}, { "inputFirst" }, {}) || first < -1 || first >= maximumRecorderInputs
                || (first >= 0 && integer(root, "schema") < 6))
                return juce::Result::fail("Invalid track hardware input.");
            track.inputFirst = static_cast<int>(first);
        }
        track.gainDb = static_cast<float>(lane["gainDb"]);
        track.pan = static_cast<float>(lane["pan"]);
        track.mute = static_cast<bool>(lane["mute"]);
        track.solo = static_cast<bool>(lane["solo"]);
        if (lane.hasProperty("monitorInput"))
        {
            if (!lane["monitorInput"].isBool())
                return juce::Result::fail("Invalid track input monitoring setting.");
            track.monitorInput = static_cast<bool>(lane["monitorInput"]);
        }
        for (const auto& entry : *clips)
        {
            if (!hasFields(entry, { "id", "asset", "take" }, { "start", "offset", "length", "fadeIn", "fadeOut" }, { "gainDb" }))
                return juce::Result::fail("Invalid clip fields.");
            const auto pass = integer(entry, "pass");
            if (entry.hasProperty("pass") && (!hasFields(entry, {}, { "pass" }, {}) || pass < 0 || pass > maximumLoopPasses))
                return juce::Result::fail("Invalid clip loop pass.");
            const auto takeNumber = integer(entry, "takeNumber");
            if (entry.hasProperty("takeNumber") && (!hasFields(entry, {}, { "takeNumber" }, {}) || takeNumber < 0 || takeNumber > 1000000))
                return juce::Result::fail("Invalid clip take number.");
            track.clips.push_back({ entry["id"].toString(), entry["asset"].toString(), entry["take"].toString(),
                integer(entry, "start"), integer(entry, "offset"), integer(entry, "length"), integer(entry, "fadeIn"),
                integer(entry, "fadeOut"), static_cast<float>(entry["gainDb"]), entry["name"].toString(), static_cast<bool>(entry["mute"]),
                static_cast<int>(pass), static_cast<int>(takeNumber) });
        }
        project.tracks.push_back(std::move(track));
    }
    if (const auto result = project.validate(); result.failed())
        return result;
    destination = std::move(project);
    return juce::Result::ok();
}

bool RecordingProject::split(int trackIndex, int clipIndex, std::int64_t frame)
{
    auto& clips = tracks.at(static_cast<std::size_t>(trackIndex)).clips;
    auto& first = clips.at(static_cast<std::size_t>(clipIndex));
    const auto left = frame - first.start;
    if (left <= 0 || left >= first.length || left < first.fadeIn || first.length - left < first.fadeOut)
        return false;
    auto second = first;
    second.id = juce::Uuid().toString();
    second.start = frame;
    second.offset += left;
    second.length -= left;
    second.fadeIn = 0;
    first.length = left;
    first.fadeOut = 0;
    clips.insert(clips.begin() + clipIndex + 1, std::move(second));
    return true;
}

bool RecordingProject::crossfade(int track, int firstClip, int secondClip)
{
    if (track < 0 || static_cast<std::size_t>(track) >= tracks.size() || firstClip < 0 || secondClip < 0 || firstClip == secondClip)
        return false;
    auto& lane = tracks[static_cast<std::size_t>(track)].clips;
    if (static_cast<std::size_t>(std::max(firstClip, secondClip)) >= lane.size())
        return false;
    auto* earlier = &lane[static_cast<std::size_t>(firstClip)];
    auto* later = &lane[static_cast<std::size_t>(secondClip)];
    if (later->start < earlier->start)
        std::swap(earlier, later);
    const auto overlap = earlier->start + earlier->length - later->start;
    if (!isActive(*earlier) || !isActive(*later) || earlier->mute || later->mute || overlap < 2
        || overlap >= earlier->length || overlap >= later->length
        || earlier->fadeIn > earlier->length - overlap || later->fadeOut > later->length - overlap)
        return false;

    // There are overlap - 1 sample intervals between the two endpoints of the linear envelope.
    earlier->fadeOut = overlap - 1;
    later->fadeIn = overlap - 1;
    return true;
}

std::unique_ptr<juce::AudioFormatReader> openProjectMix(const RecordingProject& project, juce::Result& status, std::int64_t minimumFrames)
{
    return openProjectAudio(project, status, minimumFrames, false);
}

std::unique_ptr<juce::AudioFormatReader> openProjectTracks(const RecordingProject& project, juce::Result& status, std::int64_t minimumFrames)
{
    return openProjectAudio(project, status, minimumFrames, true);
}

juce::Result importProjectAudio(const RecordingProject& project, const juce::File& input, ProjectClip& clip)
{
    auto reader = AudioFilePlayer::openReader(input);
    if (!reader || reader->numChannels < 1 || reader->numChannels > 2 || !std::isfinite(reader->sampleRate)
        || reader->sampleRate < 8000 || reader->sampleRate > 192000 || reader->lengthInSamples < 1
        || reader->lengthInSamples / reader->sampleRate > RecordingProject::maximumSeconds)
        return juce::Result::fail("Choose readable mono or stereo audio up to one hour long.");
    auto directory = project.folder.getChildFile("audio");
    if (directory.isSymbolicLink())
        return juce::Result::fail("The project audio directory is redirected.");
    if (const auto made = directory.createDirectory(); made.failed())
        return made;

    const auto name = juce::Uuid().toString() + ".wav";
    const auto channels = static_cast<int>(reader->numChannels);
    const auto ratio = reader->sampleRate / project.sampleRate;
    const auto length = std::llround(reader->lengthInSamples / ratio);
    if (length < 1 || clip.start < 0 || clip.start > std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds - length)
        return juce::Result::fail("The source does not fit at this project position.");
    juce::WavAudioFormat format;
    const auto settings = juce::AudioFormatWriterOptions{}.withSampleRate(project.sampleRate)
        .withNumChannels(channels).withBitsPerSample(32)
        .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    const auto destination = directory.getChildFile(name);
    juce::TemporaryFile temporary(destination);
    const auto result = writeAudioFile(temporary.getFile(), format, settings, [&](auto& writer)
    {
        juce::AudioBuffer<float> buffer(channels, blockSize);
        ImportSource source(*reader);
        juce::ResamplingAudioSource resampler(&source, false, channels);
        resampler.setResamplingRatio(ratio);
        resampler.prepareToPlay(blockSize, project.sampleRate);
        for (std::int64_t start = 0; start < length; start += blockSize)
        {
            if (audioFileJobCancelled())
                return juce::Result::fail("Import canceled.");
            const auto frames = static_cast<int>(std::min<std::int64_t>(blockSize, length - start));
            if (ratio == 1.0)
            {
                if (!reader->read(&buffer, 0, frames, start, true, channels == 2))
                    return juce::Result::fail("Could not read the source audio.");
            }
            else
            {
                resampler.getNextAudioBlock({ &buffer, 0, frames });
                if (!source.succeeded)
                    return juce::Result::fail("Could not decode the source audio during resampling.");
            }
            if (!writer.writeFromAudioSampleBuffer(buffer, 0, frames))
                return juce::Result::fail("Could not write the project audio.");
        }
        return juce::Result::ok();
    });
    if (result.wasOk())
    {
        if (destination.exists() || !temporary.overwriteTargetFileWithTemporary())
            return juce::Result::fail("Could not publish the project audio.");
        clip.asset = "audio/" + name;
        clip.name = input.getFileNameWithoutExtension().substring(0, 100);
        clip.length = length;
    }
    return result;
}

/// Honor both the caller's request and cancellation of the owning JUCE pool job.
static bool projectExportCanceled(const ExportControl& control)
{
    return audioFileJobCancelled() || (control.canceled && control.canceled());
}

namespace
{
/// Sequential project-rate source for the mixdown worker. Its limiter and range are reset on every pass.
class MixdownSource final : public juce::AudioSource
{
public:
    MixdownSource(juce::AudioFormatReader& input, ProjectLoop region, ProjectMasterProtection settings)
        : reader(input), range(region), protection(settings) {}

    void prepareToPlay(int, double) override
    {
        position = range.start;
        succeeded = true;
        effects.prepare(reader.sampleRate, protection);
    }

    void releaseResources() override {}

    void getNextAudioBlock(const juce::AudioSourceChannelInfo& block) override
    {
        const auto count = static_cast<int>(std::min<std::int64_t>(block.numSamples, range.end - position));
        if (count < block.numSamples)
            block.buffer->clear(block.startSample + count, block.numSamples - count);
        if (count > 0)
            succeeded &= reader.read(block.buffer, block.startSample, count, position, true, true);
        position += count;
        if (effects.isProcessing())
        {
            auto* left = block.buffer->getWritePointer(0, block.startSample);
            auto* right = block.buffer->getWritePointer(1, block.startSample);
            for (int frame = 0; frame < block.numSamples; ++frame)
            {
                const auto limited = effects.process({ left[frame], right[frame] });
                left[frame] = limited[0];
                right[frame] = limited[1];
            }
        }
    }

    bool succeeded = true;

private:
    juce::AudioFormatReader& reader;
    const ProjectLoop range;
    const ProjectMasterProtection protection;
    ProjectMasterEffects effects;
    std::int64_t position = 0;
};
} // namespace

juce::Result exportProjectMix(const RecordingProject& project, const juce::File& output, int bits,
                             const ExportControl& control, std::optional<ProjectLoop> range, ProjectMixExportOptions options)
{
    if (projectExportCanceled(control))
        return juce::Result::fail("Export canceled.");
    const auto flac = output.hasFileExtension("flac");
    const auto mp3 = output.hasFileExtension("mp3");
    if ((!flac && !mp3 && !output.hasFileExtension("wav")) || (!mp3 && bits != 16 && bits != 24 && bits != 32)
        || (flac && bits == 32) || output.exists() || output.isSymbolicLink())
        return juce::Result::fail("Choose an unused WAV, FLAC or MP3 filename and a supported bit depth.");
    if (mp3 && options.sampleRate == 0 && project.sampleRate > 48000)
        options.sampleRate = project.sampleRate / 2;
    const auto rate = options.sampleRate == 0 ? project.sampleRate : options.sampleRate;
    if (rate != 44100 && rate != 48000 && rate != 88200 && rate != 96000)
        return juce::Result::fail("Choose a supported export sample rate.");
    if (options.tailMilliseconds < 0 || options.tailMilliseconds > 10000)
        return juce::Result::fail("Choose an export tail from zero to ten seconds.");
    const auto channels = options.mono ? 1 : 2;
    if (mp3)
    {
        if (rate > 48000)
            return juce::Result::fail("Choose 44.1 or 48 kHz for MP3 export.");
        // Reuse the saved-take encoder after the same offline render used by WAV and FLAC.
        const juce::TemporaryFile rendered(output.withFileExtension("wav"));
        juce::TemporaryFile encoded(output);
        const auto canceled = [&] { return projectExportCanceled(control); };
        const auto progress = [&](float start, float extent)
        {
            return ExportControl { canceled, [&, start, extent](float p)
            {
                if (control.progress)
                    control.progress(start + extent * p);
            } };
        };
        if (const auto result = exportProjectMix(project, rendered.getFile(), 32, progress(0.0f, 0.75f), range, options); result.failed())
            return result;
        const auto source = AudioFilePlayer::openReader(rendered.getFile());
        if (!source)
            return juce::Result::fail("Could not open the rendered PCM for MP3 export.");
        const auto frames = source->lengthInSamples;
        if (const auto result = encodeTakeMp3(rendered.getFile(), encoded.getFile(), {}, rate, frames, progress(0.75f, 0.24f)); result.failed())
            return result;
        if (canceled())
            return juce::Result::fail("Export canceled.");
        if (output.exists() || output.isSymbolicLink() || !encoded.overwriteTargetFileWithTemporary())
            return juce::Result::fail("Could not publish the MP3 mixdown at the chosen filename.");
        if (control.progress)
            control.progress(1.0f);
        return juce::Result::ok();
    }
    auto status = juce::Result::ok();
    const auto source = openProjectMix(project, status);
    if (!source)
        return status;
    if (source->lengthInSamples == 0)
        return juce::Result::fail("Add audio to the project first.");
    const auto interval = range.value_or(ProjectLoop { 0, source->lengthInSamples });
    if (interval.start < 0 || interval.start >= interval.end || interval.end > source->lengthInSamples)
        return juce::Result::fail("Set export points inside the arrangement.");
    juce::WavAudioFormat wav;
    juce::FlacAudioFormat lossless;
    auto& format = flac ? static_cast<juce::AudioFormat&>(lossless) : static_cast<juce::AudioFormat&>(wav);
    auto settings = juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(channels).withBitsPerSample(bits);
    if (bits == 32)
        settings = settings.withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    const auto ratio = static_cast<double>(project.sampleRate) / rate;
    const auto regionLength = std::llround((interval.end - interval.start) / ratio);
    if (regionLength == 0)
        return juce::Result::fail("The export range is too short at that sample rate.");
    const auto length = regionLength + std::llround(rate * (options.tailMilliseconds / 1000.0));
    const auto readPass = [&](auto consume, float progressStart, float progressExtent)
    {
        MixdownSource render(*source, interval, options.includeMasterEffects ? project.masterProtection : ProjectMasterProtection {});
        juce::ResamplingAudioSource resampler(&render, false, 2);
        resampler.setResamplingRatio(ratio);
        if (ratio != 1.0)
            resampler.prepareToPlay(blockSize, rate);
        else
            render.prepareToPlay(blockSize, rate);
        juce::AudioSource& stream = ratio != 1.0 ? static_cast<juce::AudioSource&>(resampler) : render;
        juce::AudioBuffer<float> buffer(2, blockSize);
        for (std::int64_t start = 0; start < length; start += blockSize)
        {
            if (projectExportCanceled(control))
                return juce::Result::fail("Export canceled.");
            const auto frames = static_cast<int>(std::min<std::int64_t>(blockSize, length - start));
            stream.getNextAudioBlock({ &buffer, 0, frames });
            if (!render.succeeded)
                return juce::Result::fail("Could not read project audio for export.");
            if (options.mono)
            {
                buffer.addFrom(0, 0, buffer, 1, 0, frames);
                buffer.applyGain(0, 0, frames, 0.5f);
            }
            if (!consume(buffer, frames))
                return juce::Result::fail("Could not render the project audio.");
            if (control.progress)
                control.progress(progressStart + progressExtent * static_cast<float>(start + frames) / static_cast<float>(length));
        }
        return juce::Result::ok();
    };

    float gain = 1.0f;
    if (options.normalize)
    {
        float peak = 0.0f;
        const auto result = readPass([&](const auto& buffer, int frames)
        {
            for (int channel = 0; channel < channels; ++channel)
                peak = std::max(peak, buffer.getMagnitude(channel, 0, frames));
            return true;
        }, 0.0f, 0.45f);
        if (result.failed())
            return result;
        if (peak > 1.0e-12f)
            gain = juce::Decibels::decibelsToGain(-1.0f) / peak;
    }
    juce::TemporaryFile temporary(output);
    const auto result = writeAudioFile(temporary.getFile(), format, settings, [&](auto& writer)
    {
        juce::Random noise(0x435446);
        const auto ditherScale = options.dither && bits < 32 ? std::ldexp(1.0f, 1 - bits) : 0.0f;
        return readPass([&](juce::AudioBuffer<float>& buffer, int frames)
        {
            if (gain != 1.0f)
                buffer.applyGain(0, frames, gain);
            if (ditherScale != 0.0f)
                for (int channel = 0; channel < channels; ++channel)
                {
                    auto* samples = buffer.getWritePointer(channel);
                    for (int frame = 0; frame < frames; ++frame)
                    {
                        const auto first = noise.nextFloat();
                        samples[frame] += (first - noise.nextFloat()) * ditherScale;
                    }
                }
            return writer.writeFromAudioSampleBuffer(buffer, 0, frames);
        }, options.normalize ? 0.45f : 0.0f, options.normalize ? 0.54f : 0.99f);
    });
    if (result.failed())
        return result;
    if (projectExportCanceled(control))
        return juce::Result::fail("Export canceled.");
    if (output.exists() || output.isSymbolicLink() || !temporary.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Could not publish the mixdown at the chosen filename.");
    if (control.progress)
        control.progress(1.0f);
    return juce::Result::ok();
}

juce::Result exportProjectStems(const RecordingProject& project, const juce::File& folder,
                               const ExportControl& control, std::optional<ProjectLoop> range, const ProjectStemExportOptions& options)
{
    if (projectExportCanceled(control))
        return juce::Result::fail("Export canceled.");
    if (!folder.isDirectory() || folder.isSymbolicLink() || project.end() == 0)
        return juce::Result::fail("Choose a local destination for an arrangement with audio.");
    if (const auto validation = project.validate(); validation.failed())
        return validation;

    auto selectionMix = project.mixSettings();
    if (!options.selectedTracks.empty())
    {
        if (std::any_of(options.selectedTracks.begin(), options.selectedTracks.end(), [&](int track)
            { return track < 0 || static_cast<std::size_t>(track) >= project.tracks.size(); }))
            return juce::Result::fail("A selected stem track is missing.");
        for (auto& track : selectionMix.tracks)
            track.solo = false;
        for (auto& group : selectionMix.groups)
            group.solo = false;
    }
    const auto gains = projectMixGains(selectionMix);
    struct Stem { int group; std::vector<std::size_t> tracks; };
    std::vector<Stem> outputs;
    for (std::size_t i = 0; i < project.tracks.size(); ++i)
    {
        const auto& track = project.tracks[i];
        const auto& gain = gains.tracks[i];
        const auto selected = options.selectedTracks.empty() || std::find(options.selectedTracks.begin(), options.selectedTracks.end(),
            static_cast<int>(i)) != options.selectedTracks.end();
        if (!selected || (gain.stereoLeft == 0.0f && gain.stereoRight == 0.0f && gain.monoLeft == 0.0f && gain.monoRight == 0.0f)
            || std::none_of(track.clips.begin(), track.clips.end(), [&](const auto& clip) { return !clip.mute && project.isActive(clip); }))
            continue;
        const auto group = options.combineGroups ? track.outputGroup : 0;
        const auto existing = std::find_if(outputs.begin(), outputs.end(), [group](const auto& out) { return group > 0 && out.group == group; });
        if (existing == outputs.end())
            outputs.push_back({ group, { i } });
        else
            existing->tracks.push_back(i);
    }
    if (outputs.empty())
        return juce::Result::fail("No audible tracks to export.");

    const auto safeTitle = juce::File::createLegalFileName(project.name);
    const auto name = safeTitle.isNotEmpty() ? safeTitle + " Stems" : juce::String("Project Stems");
    juce::TemporaryFile staging(folder.getNonexistentChildFile(name, {}, false));
    if (const auto created = staging.getFile().createDirectory(); created.failed())
        return created;
    const auto cleanup = juce::ScopeGuard { [&] { staging.getFile().deleteRecursively(); } };
    for (std::size_t index = 0; index < outputs.size(); ++index)
    {
        const auto& output = outputs[index];
        const auto first = output.tracks.front();
        auto stem = project;
        stem.masterGainDb = 0.0f;
        stem.masterMute = false;
        stem.masterProtection = {};
        for (auto& group : stem.groups)
            group.solo = false;
        for (std::size_t j = 0; j < stem.tracks.size(); ++j)
        {
            auto& track = stem.tracks[j];
            track.mute = !std::binary_search(output.tracks.begin(), output.tracks.end(), j);
            track.solo = false;
            if (!options.useTrackMix)
            {
                track.gainDb = 0.0f;
                track.pan = 0.0f;
                track.outputGroup = 0;
            }
        }
        const auto filename = output.group > 0 ? "Group " + juce::String(output.group) + ".wav"
            : juce::String(static_cast<int>(first + 1)).paddedLeft('0', 2)
                + " " + juce::File::createLegalFileName(stem.tracks[first].name) + ".wav";
        const ExportControl stemControl { control.canceled, [&](float progress)
        {
            if (control.progress)
                control.progress(0.99f * (static_cast<float>(index) + progress) / static_cast<float>(outputs.size()));
        } };
        if (const auto result = exportProjectMix(stem, staging.getFile().getChildFile(filename), 24, stemControl, range); result.failed())
            return result;
    }
    if (projectExportCanceled(control))
        return juce::Result::fail("Export canceled.");
    if (staging.getTargetFile().exists() || staging.getTargetFile().isSymbolicLink() || !staging.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Could not publish the stem folder.");
    if (control.progress)
        control.progress(1.0f);
    return juce::Result::ok();
}
} // namespace cyfrin
