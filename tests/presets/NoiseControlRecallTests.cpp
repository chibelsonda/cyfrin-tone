#include "apps/plugin/Processor.h"
#include "core/audio/OfflinePresetRender.h"
#include "features/presets/NoiseControlPresets.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <span>
#include <stdexcept>
#include <thread>
#include <utility>

namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

/// Verify gate placement, custom IR recall, and the response to idle noise and a decaying note.
void verifyFactoryInputCleanup(cyfrin::Processor& processor, const juce::File& folder)
{
    using namespace cyfrin;
    using namespace std::chrono_literals;
    constexpr unsigned rate = 48000;
    const auto catalog = studioPresets();
    const auto find = [&](std::string_view id)
    {
        const auto preset = std::ranges::find_if(catalog, [id](const Preset& item) { return item.id == id; });
        expect(preset != catalog.end(), "Missing Factory preset for input cleanup");
        return preset;
    };
    const auto select = [&](auto preset)
    {
        expect(processor.selectFactoryPreset(static_cast<std::size_t>(preset - catalog.begin())),
               "Could not recall Factory input cleanup");
    };

    const auto clean = find("harbor-clean");
    select(clean);
    expect(!processor.routingState().chain.contains(Slot::softGate), "The clean rig gained unnecessary gating");

    const auto ir = folder.getChildFile("preset-input-cleanup.wav");
    writeWave(ir.getFullPathName().toStdString(), { rate, { 0.8f, 0.3f, -0.2f, -0.1f }, {} });
    processor.prepareToPlay(rate, 128);
    processor.requestAsset(Slot::cabinet, ir);
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (processor.assetStatus(Slot::cabinet).loading && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(2ms);
    expect(processor.assetStatus(Slot::cabinet).custom, "Could not load a cabinet IR before preset recall");
    select(find("loxley-lead"));
    expect(processor.assetStatus(Slot::cabinet).custom
               && processor.routingState().chain.visiblePosition(Slot::softGate) == 0
               && processor.effectEnabled(Slot::softGate),
           "The gated stock amp lost the custom IR or failed to put Velvet Gate at the input");
    processor.releaseResources();

    const auto artist = find("slash-welcome-to-the-jungle");
    select(artist);
    expect(processor.routingState().chain.visiblePosition(Slot::softGate) == 0
               && processor.effectEnabled(Slot::softGate),
           "The artist rig did not recall its active input gate");

    Wave input { rate, std::vector<float>(rate * 3), {} };
    constexpr auto angular = 2.0 * std::numbers::pi;
    for (std::size_t i = 0; i < rate; ++i)
    {
        const auto time = static_cast<double>(i) / rate;
        input.left[i] = 0.00035f * static_cast<float>(std::sin(angular * 180.0 * time));
        input.left[rate + i] = static_cast<float>(0.03 * std::exp(-2.75 * time) * std::sin(angular * 220.0 * time));
    }
    auto bypassed = *artist;
    bypassed.values[index(Param::softGateOn)] = 0.0f;
    const auto baseline = renderOfflinePreset(input, bypassed);
    const auto gated = renderOfflinePreset(std::move(input), *artist);
    const auto power = [](const Wave& wave, unsigned beginMs, unsigned endMs)
    {
        const auto first = beginMs * rate / 1000;
        const auto count = endMs * rate / 1000 - first;
        double sum = 0.0;
        for (const auto sample : std::span(wave.left).subspan(first, count))
            sum += static_cast<double>(sample) * sample;
        return sum / count;
    };
    expect(power(gated, 500, 900) < 0.5 * power(baseline, 500, 900), "Velvet Gate barely reduced idle input noise");
    for (const auto& [begin, end] : { std::pair { 1020u, 1100u }, std::pair { 1800u, 1990u }, std::pair { 2060u, 2220u } })
    {
        const auto withoutGate = power(baseline, begin, end);
        expect(withoutGate > 1.0e-9 && power(gated, begin, end) > 0.95 * withoutGate,
               "Velvet Gate shortened the quiet note, sustain, or delay tail");
    }
}
}

/// Exercise the Factory cleanup choices and independent plug-in gate instances.
void runNoiseControlRecallTests(const juce::File& folder)
{
    using namespace cyfrin;
    auto processor = std::make_unique<Processor>();
    verifyFactoryInputCleanup(*processor, folder);
    const auto reference = noiseControlPresets();
    expect(reference.size() == 13, "Noise control factory rigs are incomplete");
    const auto catalog = studioPresets();
    for (const auto& preset : reference)
    {
        const auto entry = std::ranges::find_if(catalog, [&](const Preset& item)
        {
            return std::string_view(item.id) == preset.id;
        });
        expect(entry != catalog.end() && processor->selectFactoryPreset(static_cast<std::size_t>(entry - catalog.begin()))
            && processor->routingState().chain == presetRack(preset), "Noise control factory rig recall lost its rack");
    }

    const auto studio = std::ranges::find_if(catalog, [](const Preset& item)
    {
        return std::string_view(item.id) == "noise-studio-precision";
    });
    expect(processor->selectFactoryPreset(static_cast<std::size_t>(studio - catalog.begin())), "Could not load Precision Gate");
    processor->removeEffect(Slot::amp);
    processor->removeEffect(Slot::cabinet);
    expect(processor->duplicateEffect(Slot::studioGate), "Could not duplicate Precision Gate");
    auto parameter = [&](Slot slot, Param id) -> juce::RangedAudioParameter&
    {
        auto* result = processor->automation().getParameter(Processor::parameterId(slot, id));
        expect(result != nullptr, "A gate host parameter is missing");
        return *result;
    };
    auto set = [&](Slot slot, Param id, float value)
    {
        auto& control = parameter(slot, id);
        control.setValueNotifyingHost(control.convertTo0to1(value));
    };
    set(Slot::studioGate, Param::studioGateThreshold, -30);
    set(Slot::studioGate2, Param::studioGateThreshold, -66);
    set(Slot::studioGate, Param::studioGateSource, static_cast<float>(GateKeySource::external));
    set(Slot::studioGate, Param::studioGateLookahead, 1);
    set(Slot::studioGate, Param::studioGateDetector, 0);
    set(Slot::studioGate, Param::studioGateRelease, 15);
    processor->setEffectEnabled(Slot::studioGate2, false);

    auto layout = processor->getBusesLayout();
    expect(layout.inputBuses.size() == 2, "Native plugin did not declare the optional sidechain input");
    layout.inputBuses.set(1, juce::AudioChannelSet::mono());
    expect(processor->setBusesLayout(layout), "Native plugin did not accept a mono sidechain");
    processor->prepareToPlay(48000, 256);
    expect(processor->getLatencySamples() == static_cast<int>(Engine::latency) + 144,
           "Native plugin did not report the engaged gate's 3 ms lookahead");

    juce::MemoryBlock saved;
    processor->getStateInformation(saved);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    expect(xml && xml->getIntAttribute("version") == 108, "Noise control rig serialized with the wrong version");
    expect(processor->selectFactoryPreset(0) && processor->importState(saved.getData(), static_cast<int>(saved.getSize())),
           "Noise control rig did not restore through the native processor");
    const auto& threshold = parameter(Slot::studioGate2, Param::studioGateThreshold);
    expect(std::abs(threshold.convertFrom0to1(threshold.getValue()) + 66.0f) < 0.01f
        && !processor->effectEnabled(Slot::studioGate2), "The second gate lost its own settings or bypass state");

    const auto play = [&](float key)
    {
        juce::AudioBuffer<float> block(2, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 75; ++i)
        {
            for (int frame = 0; frame < block.getNumSamples(); ++frame)
            {
                block.setSample(0, frame, 0.005f);
                const auto pitch = 2.0f * std::numbers::pi_v<float> * 220.0f / 48000.0f;
                block.setSample(1, frame, key * std::sin(pitch * static_cast<float>(i * block.getNumSamples() + frame)));
            }
            processor->processBlock(block, midi);
        }
        // The sidechain shares the channel-2 buffer with the right output for mono-in/stereo-out.
        expect(std::abs(block.getSample(0, 200) - block.getSample(1, 200)) < 1.0e-6f,
               "An external sidechain leaked into the audible right channel");
        return block.getSample(0, 200);
    };
    expect(play(0.15f) > 0.002f && play(0.0f) < 0.0002f,
           "The host sidechain did not independently open and close the gate");
    expect(processor->gateReadings(Slot::studioGate).keyAvailable, "An enabled host sidechain reported unavailable");
    processor->releaseResources();
}
