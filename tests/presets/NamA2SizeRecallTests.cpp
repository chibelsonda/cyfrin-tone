#include "apps/plugin/Processor.h"
#include "features/recorder/TakeAutomation.h"

#include <array>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <thread>

namespace cyfrin::test
{
void verifyCaptureOversamplingHidden(Processor& processor);
}

namespace
{
using namespace cyfrin;
using namespace std::chrono_literals;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

/// Keep advancing the host's audio blocks while a worker prepares a replacement voice.
void finishAssetChange(Processor& processor, Slot slot)
{
    constexpr int blockSize = 128;
    juce::AudioBuffer<float> audio(2, blockSize);
    juce::MidiBuffer midi;
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    int frame = 0;
    const auto renderBlock = [&]
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const auto sample = 0.1f * std::sin(0.045f * static_cast<float>(frame++));
            audio.setSample(0, i, sample);
            audio.setSample(1, i, sample);
        }
        const juce::ScopedLock callbackLock(processor.getCallbackLock());
        processor.processBlock(audio, midi);
        expect(std::isfinite(audio.getMagnitude(0, 0, blockSize)), "A2 change returned invalid audio");
    };
    while (processor.assetStatus(slot).loading && std::chrono::steady_clock::now() < deadline)
    {
        renderBlock();
        std::this_thread::sleep_for(2ms);
    }
    // Let the existing latency-aligned asset fade complete after the worker publishes the model.
    for (int i = 0; i < 8; ++i)
        renderBlock();
    const auto asset = processor.assetStatus(slot);
    if (asset.loading || !asset.canSelectA2Size)
        throw std::runtime_error("A2 container preparation failed: " + asset.message.toStdString());
}

/// Round-trip a Nano switch followed by a Standard switch on the same capture path.
void checkTimeline(const juce::File& folder, const juce::File& capture)
{
    const auto file = folder.getChildFile("A2 automation.json");
    const std::array events {
        TakeAssetEvent { 128, Slot::amp, capture, {}, capture.getSize(), capture.getLastModificationTime(), NamA2Size::nano },
        TakeAssetEvent { 256, Slot::amp, capture, {}, capture.getSize(), capture.getLastModificationTime() }
    };
    expect(writeTakeAutomation(file, {}, {}, events).wasOk(), "Could not save A2 size events");
    std::vector<TakeAutomationEvent> parameters;
    std::vector<TakeAssetEvent> assets;
    expect(readTakeAutomation(file, 512, parameters, nullptr, &assets).wasOk() && assets.size() == 2
               && assets[0].frame == 128 && assets[0].a2Size == NamA2Size::nano && assets[0].source == capture
               && assets[1].frame == 256 && assets[1].a2Size == NamA2Size::standard,
           "Recorded A2 selections did not survive the timeline round-trip");
}
} // namespace

/// Exercise the host-facing asset switch, duplication, rig recall, and Recorder serialization.
void runNamA2SizeRecallTests(const juce::File& folder, const juce::File& capture)
{
    using namespace cyfrin;
    auto processor = std::make_unique<Processor>();
    processor->prepareToPlay(44100.0, 128);
    processor->requestAsset(Slot::amp, capture);
    finishAssetChange(*processor, Slot::amp);
    expect(processor->assetStatus(Slot::amp).a2Size == NamA2Size::standard, "New A2 loads did not default to Standard");
    cyfrin::test::verifyCaptureOversamplingHidden(*processor);
    const auto latency = processor->getLatencySamples();

    processor->selectA2Size(Slot::amp, NamA2Size::nano);
    finishAssetChange(*processor, Slot::amp);
    expect(processor->assetStatus(Slot::amp).a2Size == NamA2Size::nano && processor->getLatencySamples() == latency,
           "Switching to Nano failed or changed the rig latency");
    expect(processor->duplicateEffect(Slot::amp), "Could not duplicate the A2 amp");
    finishAssetChange(*processor, Slot::amp2);
    expect(processor->assetStatus(Slot::amp2).a2Size == NamA2Size::nano, "Duplicating the amp lost its A2 selection");
    processor->selectA2Size(Slot::amp2, NamA2Size::standard);
    finishAssetChange(*processor, Slot::amp2);

    juce::MemoryBlock saved;
    processor->getStateInformation(saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    expect(xml && xml->getIntAttribute("version") == 109 && xml->getStringAttribute("modelSize") == "nano"
               && !xml->hasAttribute("modelSize2"), "The rig failed to store the A2 sizes by amp slot");
    auto restored = std::make_unique<Processor>();
    restored->prepareToPlay(44100.0, 128);
    expect(restored->importState(saved.getData(), static_cast<int>(saved.getSize())), "Could not restore the saved A2 rig");
    finishAssetChange(*restored, Slot::amp);
    finishAssetChange(*restored, Slot::amp2);
    expect(restored->assetStatus(Slot::amp).a2Size == NamA2Size::nano
               && restored->assetStatus(Slot::amp2).a2Size == NamA2Size::standard, "Rig recall mixed up A2 selections");

    xml->removeAttribute("modelSize");
    xml->setAttribute("version", 108);
    juce::AudioProcessor::copyXmlToBinary(*xml, saved);
    expect(restored->importState(saved.getData(), static_cast<int>(saved.getSize())), "Could not restore a pre-selector A2 rig");
    finishAssetChange(*restored, Slot::amp);
    expect(restored->assetStatus(Slot::amp).a2Size == NamA2Size::standard, "Pre-selector A2 rigs did not restore Standard");
    checkTimeline(folder, capture);
}
