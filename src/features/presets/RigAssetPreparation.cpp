#include "features/presets/RigAssetPreparation.h"

#include "core/serialization/Wave.h"

#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <utility>

namespace cyfrin
{
namespace
{
/// Convert a JUCE filename to the portable decoder path without losing Unicode on Windows.
std::filesystem::path localPath(const juce::File& file)
{
   #if JUCE_WINDOWS
    return std::filesystem::path(file.getFullPathName().toWideCharPointer());
   #else
    return std::filesystem::path(file.getFullPathName().toStdString());
   #endif
}

/// Read a bounded reverb IR and prepare stereo samples at the rig rate in Hz.
Wave readReverbImpulse(const juce::File& file, double rate)
{
    if (file == juce::File())
        return {};
    constexpr auto maximumFrames = ConvolutionReverb::maximumSeconds * 192000;
    const auto source = readWave(localPath(file), maximumFrames, 4 * 1024 * 1024);
    if (source.left.size() > ConvolutionReverb::maximumSeconds * source.rate)
        throw std::runtime_error("Reverb IR exceeds the two-second limit");
    return prepareStereoImpulse(source, rate, static_cast<std::size_t>(std::ceil(rate * ConvolutionReverb::maximumSeconds)));
}

} // namespace

juce::String factoryAssetTitle(Slot slot, CabinetModel model)
{
    switch (assetEffect(slot))
    {
        case Effect::cabinet: return juce::String::fromUTF8(cabinetModels[index(model)].name)
                                  + juce::String::fromUTF8(" · Modeled IR");
        case Effect::convolutionReverb: return "Factory Chamber IR";
        default: return "Circuit model";
    }
}

void PreparedAsset::storeIn(Engine::RigAssets& rig, Slot slot)
{
    const auto bank = assetBank(slot);
    if (cabinet != nullptr)
        rig.cabinets[bank] = std::move(cabinet);
    else if (reverb != nullptr)
        rig.reverbs[bank] = std::move(reverb);
    else
        rig.models[bank] = std::move(model);
}

void PreparedAsset::publish(Engine& engine, Slot slot)
{
    if (cabinet != nullptr)
        engine.publishCabinet(std::move(cabinet), slot);
    else if (reverb != nullptr)
        engine.publishReverb(std::move(reverb), slot);
    else
        engine.replaceModel(std::move(model), slot);
}

PreparedAsset prepareAsset(Slot slot, const juce::File& source, double rate, CabinetVoicing cabinet,
                           CabinetConvolution mode, NamA2Size size)
{
    PreparedAsset result;
    result.title = source == juce::File() ? factoryAssetTitle(slot, cabinet.model) : source.getFileName();
    if (assetEffect(slot) == Effect::cabinet)
    {
        const auto impulse = source == juce::File() ? std::vector<float> {}
            : prepareLimitedImpulse(readWave(localPath(source), maximumCabinetImpulseSamples, 1024 * 1024),
                                    rate, cabinetConvolutionInfo(mode).impulseSamples, maximumCabinetImpulseSamples);
        result.cabinet = Engine::prepareCabinet(rate, impulse, cabinet, mode);
        if (source != juce::File())
            result.title = juce::String::fromUTF8("Custom IR · ") + result.title;
    }
    else if (assetEffect(slot) == Effect::convolutionReverb)
        result.reverb = Engine::prepareReverb(rate, readReverbImpulse(source, rate));
    else
    {
        result.model = NamModel::load(source == juce::File() ? std::filesystem::path() : localPath(source), rate, size);
        if (!result.model->displayName().empty())
            result.title = juce::String(result.model->displayName());
        if (result.model->includesCabinet())
            result.title += juce::String::fromUTF8(" · Cab included");
    }
    return result;
}

} // namespace cyfrin
