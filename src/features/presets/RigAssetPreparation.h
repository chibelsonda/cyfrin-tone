#pragma once

#include "core/audio/Engine.h"

#include <juce_core/juce_core.h>

namespace cyfrin
{
/// Serialized rig attribute and the first preset version that interprets it.
struct RigAssetKey
{
    Slot slot;
    const char* attribute;
    int firstVersion = 1;
};

inline constexpr std::array rigAssetKeys {
    RigAssetKey { Slot::cabinet, "cabinet" }, RigAssetKey { Slot::amp, "model" },
    RigAssetKey { Slot::cabinet2, "cabinet2", 5 }, RigAssetKey { Slot::amp2, "model2", 5 },
    RigAssetKey { Slot::convolutionReverb, "reverbIR", 31 }, RigAssetKey { Slot::convolutionReverb2, "reverbIR2", 31 },
    RigAssetKey { Slot::cabinet3, "cabinet3", 121 }, RigAssetKey { Slot::amp3, "model3", 121 },
    RigAssetKey { Slot::cabinet4, "cabinet4", 121 }, RigAssetKey { Slot::amp4, "model4", 121 }
};

/// Slot and source configuration shared by preset validation and asset loading.
struct RigAssetSource
{
    Slot slot = Slot::count;
    juce::File file;
    CabinetVoicing cabinet;
    NamA2Size size = NamA2Size::standard;

    bool operator==(const RigAssetSource&) const = default;
};

/// A prepared, unused DSP instance. Move it into a new rig or publish it through the engine's asset handoff.
struct PreparedAsset
{
    std::unique_ptr<Cabinet> cabinet;
    std::unique_ptr<NamModel> model;
    std::unique_ptr<ConvolutionReverb> reverb;
    juce::String title;

    NamCalibration calibration() const noexcept { return model != nullptr ? model->calibration() : NamCalibration {}; }
    bool canSelectA2Size() const noexcept { return model != nullptr && model->canSelectA2Size(); }

    /// Transfer the instance to the bank used when preparing a complete engine.
    void storeIn(Engine::RigAssets& rig, Slot slot);
    /// Transfer the instance through the engine's normal per-slot publication path.
    void publish(Engine& engine, Slot slot);
};

/// Return the title of the built-in asset for this slot.
juce::String factoryAssetTitle(Slot slot, CabinetModel model = CabinetModel::foundry);

/// Decode and prepare the asset at rate in Hz. Run off the audio callback before publishing it.
PreparedAsset prepareAsset(Slot slot, const juce::File& source, double rate, CabinetVoicing cabinet,
                           CabinetConvolution mode, NamA2Size size = NamA2Size::standard);
} // namespace cyfrin
