#pragma once

#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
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
    std::array<unsigned, slotCount> assetRevisions {};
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

// Render the saved DI to a new, latency-compensated stereo WAV on a worker.
/// Render the take's dry audio through an independent prepared rig.
/// @param replayAutomation Replay the original take's automation timeline.
/// @param registerVersion Add the finished render to the standalone take library.
/// @param control Optional worker-side cancellation and progress callbacks.
TakeFileResult reampTake(const Recorder::Take& take, const juce::File& destination, const ReampRig& rig,
                         bool replayAutomation = false, bool registerVersion = true, const ExportControl& control = {});

/// Render an arrangement's selected dry stem through an independent rig without changing the take library.
/// @param source WAV stem in the take folder. Recorded automation belongs only to the original guitar DI.
TakeFileResult reampProjectInput(const Recorder::Take& take, const juce::File& source, const juce::File& destination,
                                 const ReampRig& rig, bool replayAutomation = false, const ExportControl& control = {});
} // namespace cyfrin
