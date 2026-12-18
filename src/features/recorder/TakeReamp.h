#pragma once

#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/analyzer/ToneComparison.h"
#include "features/recorder/ReampLibrary.h"
#include "features/recorder/TakeAudioFiles.h"

namespace cyfrin
{
/// Offline snapshot of both parameter banks, routing, latency mode, and asset preparation callbacks.
struct ReampRig
{
    RackPlayback playback;
    Values primary, duplicates;
    double tempo = defaultTempo;
    CabinetConvolution convolution = CabinetConvolution::standard;
    unsigned cabinetOverrides = 0;
    bool midiBypass = false;
    bool primaryAmpCaptured = false;
    bool primaryCabinetCustom = false;
    CabinetVoicing primaryCabinet;
    std::array<unsigned, index(Slot::cabinet4) + 1> assetRevisions {};
    std::vector<juce::File> dependencies; // Referenced rig files for worker-side freeze invalidation.
    // Owns the asset selections so the worker never needs the live processor.
    std::function<Engine::RigAssets(int sampleRate)> prepareAssets;
    std::function<void(Engine& engine, const TakeAssetEvent& event, int sampleRate)> applyAsset;
    std::function<bool()> assetsUnchanged;

    bool hasPrimaryCircuitAmp() const noexcept
    {
        return playback.chain.contains(Slot::amp) && primary[index(Param::ampOn)] >= 0.5f && !primaryAmpCaptured;
    }

    bool hasPrimaryModeledCabinet() const noexcept
    {
        return playback.chain.contains(Slot::cabinet) && primary[index(Param::cabOn)] >= 0.5f && !primaryCabinetCustom;
    }

    bool sameSettingsAs(const ReampRig& other) const noexcept
    {
        return playback.chain == other.playback.chain && primary == other.primary && duplicates == other.duplicates
            && tempo == other.tempo && convolution == other.convolution && cabinetOverrides == other.cabinetOverrides
            && midiBypass == other.midiBypass && primaryAmpCaptured == other.primaryAmpCaptured
            && primaryCabinetCustom == other.primaryCabinetCustom && primaryCabinet == other.primaryCabinet
            && assetRevisions == other.assetRevisions;
    }
};

/// A prepared fixed rig for a secondary recording input. The worker constructs it and the callback owns DSP state during capture.
class PreparedRecordingRig final
{
public:
    /// Prepare assets and scratch outside the callback at the current device rate in Hz.
    PreparedRecordingRig(const ReampRig& rig, int sampleRate);
    /// Process the selected mono hardware input and return borrowed stereo output until the next render.
    const juce::AudioBuffer<float>* render(const juce::AudioBuffer<float>& input, int channel) noexcept;
    int sampleRate() const noexcept { return rate; }
    int latency() const noexcept { return delay; }
    /// Check that the captured rig's external model and IR files still match the prepared versions. Control side only.
    bool assetsUnchanged() const;

private:
    RackPlayback playback;
    Values primary, duplicates;
    double tempo;
    bool bypass;
    int rate, delay;
    std::function<bool()> checkAssets;
    Engine engine;
    juce::AudioBuffer<float> scratch { 2, 65536 };
    juce::AudioBuffer<float> view;
};

/// Render a latency-compensated stereo WAV on a worker through an independent prepared rig.
/// Allow 4–90 seconds of decay and report a warning if the tail reaches the limit.
/// @param replayAutomation Replay the original take's automation timeline.
/// @param registerVersion Add the finished render to the standalone take library.
/// @param control Optional worker-side cancellation and progress callbacks.
TakeFileResult reampTake(const Recorder::Take& take, const juce::File& destination, const ReampRig& rig,
                         bool replayAutomation = false, bool registerVersion = true, const ExportControl& control = {});

struct RecordingProject;
struct ProjectClip;

/// Rebase recorded wah, volume and pitch pedal positions onto an assembled mono DI on the file worker.
/// The incoming phrase owns controls at each edit. Overlapping regions have ambiguous control order and fail.
/// @param position Placement returned by writeCompositeDI. The source must be the corresponding mono render.
TakeFileResult reampCompositeExpression(const RecordingProject& project, int lane, const ProjectClip& position,
                                        const juce::File& source, const juce::File& destination, const ReampRig& rig,
                                        const ExportControl& control = {});

/// Render an arrangement's selected dry stem through an independent rig without changing the take library.
/// @param source WAV stem in the take folder. Recorded automation belongs only to the original guitar DI.
TakeFileResult reampProjectInput(const Recorder::Take& take, const juce::File& source, const juce::File& destination,
                                 const ReampRig& rig, bool replayAutomation = false, const ExportControl& control = {});

/// Build a level-matched A/B phrase from a mono DI and its aligned original processed take on the file worker.
/// @param alternate Optional pinned A rig. Render both snapshots from the same DI before matching.
/// @param dryStart Original DI offset in source frames.
/// @param wetStart Corresponding processed offset including any legacy source advance.
/// @param frames Maximum source frames to audition, capped to 15 seconds for bounded memory and render time.
ToneComparison makeReampComparison(const juce::File& dry, const juce::File& wet, std::int64_t dryStart,
                                  std::int64_t wetStart, std::int64_t frames, const ReampRig& rig,
                                  const ReampRig* alternate = nullptr);
} // namespace cyfrin
