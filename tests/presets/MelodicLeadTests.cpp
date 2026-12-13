#include "apps/plugin/Processor.h"
#include "core/serialization/Wave.h"
#include "features/presets/UserPresets.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>

namespace
{
using namespace cyfrin;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

struct RenderReading
{
    float peak = 0.0f;
    double tailEnergy = 0.0, stereoTailEnergy = 0.0;
};

RenderReading renderPhrase(Processor& processor, const Wave& input)
{
    constexpr int blockSize = 128;
    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer midi;
    processor.prepareToPlay(input.rate, blockSize);
    RenderReading result;
    const auto finish = input.left.size() + input.rate;
    for (std::size_t offset = 0; offset < finish; offset += blockSize)
    {
        buffer.clear();
        if (offset < input.left.size())
        {
            const auto frames = static_cast<int>(std::min<std::size_t>(blockSize, input.left.size() - offset));
            buffer.copyFrom(0, 0, input.left.data() + offset, frames);
        }
        processor.processBlock(buffer, midi);
        for (int frame = 0; frame < blockSize; ++frame)
        {
            const auto left = buffer.getSample(0, frame), right = buffer.getSample(1, frame);
            expect(std::isfinite(left) && std::isfinite(right), "Melodic Lead produced an invalid sample");
            result.peak = std::max({ result.peak, std::abs(left), std::abs(right) });
            if (offset >= input.left.size() + Engine::latency)
            {
                result.tailEnergy += (left * left + right * right) * 0.5;
                result.stereoTailEnergy += (left - right) * (left - right);
            }
        }
    }
    processor.releaseResources();
    return result;
}
} // namespace

void runMelodicLeadTests(const juce::File& folder, const juce::File& reference)
{
    using namespace cyfrin;
    auto processor = std::make_unique<Processor>();
    const auto catalog = studioPresets();
    const auto recall = [&](std::string_view id)
    {
        const auto found = std::ranges::find_if(catalog, [id](const auto& preset) { return preset.id == id; });
        return found != catalog.end() && processor->selectFactoryPreset(static_cast<std::size_t>(found - catalog.begin()));
    };
    expect(recall("melodic-lead"), "Studio could not recall the Melodic Lead preset");
    constexpr std::array expected { Slot::gate, Slot::compressor, Slot::midBoostOverdrive, Slot::amp,
                                    Slot::cabinet, Slot::equalizer, Slot::delay, Slot::plateReverb };
    const auto chain = processor->routingState().chain;
    expect(chain.valid() && chain.included.count() == expected.size()
               && std::equal(expected.begin(), expected.end(), chain.order.begin())
               && std::ranges::all_of(expected, [&](Slot slot) { return processor->effectEnabled(slot); }),
           "Melodic Lead lost one of its eight active stages or their order");
    expect(processor->ampModel(Slot::amp) == AmpModel::orison
               && processor->assetStatus(Slot::cabinet).cabinet == CabinetModel::foundry
               && processor->activePresetProgram() == -1, "Reference model or reserved MIDI program changed");

    const auto baseline = processor->values();
    expect(param(baseline, Param::compThreshold) == -23.0f, "Melodic Lead lost its reference Relay threshold");
    auto sustain = baseline;
    sustain[index(Param::compThreshold)] = -30.0f;
    expect(recall("melodic-lead-sustain") && processor->values() == sustain
               && processor->routingState().chain == chain
               && processor->assetStatus(Slot::cabinet).cabinet == CabinetModel::foundry
               && processor->activePresetProgram() == -1,
           "Melodic Lead Sustain changed the reference rig beyond the Relay threshold or claimed a MIDI program");
    expect(recall("melodic-lead") && processor->values() == baseline, "Switching back did not restore the reference rig");

    juce::MemoryBlock state;
    processor->getStateInformation(state);
    const UserPresets library(folder.getChildFile("Presets"));
    juce::File file;
    expect(library.save("Set Lead", state, file).wasOk() && processor->selectFactoryPreset(0)
               && processor->routingState().chain == RackChain {} && processor->importPresetFile(file)
               && processor->routingState().chain == chain,
           "Melodic Lead did not round-trip or a legacy factory rig inherited the reference chain");

    const auto path = reference.getFullPathName().toStdString();
    const auto input = readWave(std::filesystem::path(std::u8string(path.begin(), path.end())), 48000 * 15, 2 * 1024 * 1024);
    const auto wet = renderPhrase(*processor, input);
    processor->setEffectEnabled(Slot::delay, false);
    processor->setEffectEnabled(Slot::plateReverb, false);
    const auto dry = renderPhrase(*processor, input);
    expect(wet.peak > 0.05f && wet.peak < 0.85f && wet.tailEnergy > 0.001
               && wet.stereoTailEnergy > 0.001 && wet.tailEnergy > 100.0 * dry.tailEnergy,
           "The reference DI did not render with adequate headroom and a distinct stereo delay and plate tail");
}
