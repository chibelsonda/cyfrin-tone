#include "apps/plugin/Processor.h"
#include "features/recorder/TakeAutomation.h"
#include "ui/hardware/CabinetPanel.h"

#include <chrono>
#include <stdexcept>
#include <thread>

namespace
{
using namespace cyfrin;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

/// Wait for the cabinet worker to publish the requested position.
Processor::AssetStatus ready(Processor& processor, Slot slot)
{
    using namespace std::chrono_literals;
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    auto asset = processor.assetStatus(slot);
    while (asset.loading && std::chrono::steady_clock::now() < deadline)
    {
        std::this_thread::sleep_for(2ms);
        asset = processor.assetStatus(slot);
    }
    expect(!asset.loading, "Cabinet placement preparation timed out");
    return asset;
}

/// Find an editor control by its accessible name inside the editor or callout.
template<class Control>
Control* control(juce::Component& component, juce::StringRef title)
{
    for (auto* child : component.getChildren())
    {
        if (auto* item = dynamic_cast<Control*>(child); item && item->getTitle() == title)
            return item;
        if (auto* item = control<Control>(*child, title))
            return item;
    }
    return nullptr;
}

/// Submit a complete edit through the same callout used in Studio.
void adjustInStudio(Processor& processor)
{
    juce::Component root;
    root.setSize(900, 640);
    root.setVisible(true);
    ui::CabinetPanel panel(processor);
    root.addAndMakeVisible(panel);
    panel.setBounds(0, 300, 700, 165);
    auto* position = control<juce::TextButton>(panel, "Fine microphone placement");
    expect(position && position->isVisible() && panel.getLocalBounds().contains(position->getBounds()), "No microphone position control");
    position->onClick();
    auto* offset = control<juce::Slider>(root, "Microphone offset");
    auto* distance = control<juce::Slider>(root, "Microphone distance");
    auto* aim = control<juce::Slider>(root, "Microphone aim offset");
    auto* apply = control<juce::TextButton>(root, "Apply microphone position");
    expect(offset && distance && aim && apply, "The placement editor did not expose offset, distance, and aim");
    offset->setValue(3.4);
    distance->setValue(12.7);
    aim->setValue(-23.0);
    apply->onClick();
}

/// Verify both fine microphone positions survive the Recorder asset timeline.
void verifyAutomation(const juce::File& folder, CabinetVoicing voicing)
{
    const auto file = folder.getChildFile("Cabinet Automation.json");
    const std::array assets { TakeAssetEvent { 64, Slot::cabinet2, {}, voicing } };
    expect(writeTakeAutomation(file, {}, {}, assets).wasOk(), "Could not save microphone placement automation");
    std::vector<TakeAssetEvent> restored;
    std::vector<TakeAutomationEvent> parameters;
    expect(readTakeAutomation(file, 512, parameters, nullptr, &restored).wasOk()
           && restored.size() == 1 && restored.front().cabinet == voicing,
           "Microphone adjustment was lost from Recorder reamp metadata");
    const auto position = juce::String(encodeCabinetMicAdjustment(voicing.primaryAdjustment));
    expect(file.replaceWithText(file.loadFileAsString().replace(position, "-999,0,0"))
           && readTakeAutomation(file, 512, parameters, nullptr, &restored).failed(),
           "Recorder automation accepted an impossible microphone position");
}
} // namespace

/// Exercise the real position editor, asset worker, duplicate slots, and both persistent formats.
void runCabinetMicPositionTests(const juce::File& folder)
{
    using namespace cyfrin;
    auto processor = std::make_unique<Processor>();
    processor->prepareToPlay(48000.0, 128);
    expect(processor->selectFactoryPreset(0), "Could not load the cabinet reference rig");
    ready(*processor, Slot::cabinet);
    processor->selectCabinetMicrophone(Slot::cabinet, CabinetMicrophone::coilD1);
    auto primary = ready(*processor, Slot::cabinet);
    expect(primary.microphone == CabinetMicrophone::coilD1, "The default position switch did not take effect");
    const auto latency = processor->getLatencySamples();
    adjustInStudio(*processor);
    primary = ready(*processor, Slot::cabinet);
    constexpr CabinetMicAdjustment front { 34, 42, -23 }, blend { -28, 19, 31 }, copied { 16, 72, 5 };
    expect(primary.primaryAdjustment == front, "The UI edit did not reach the cabinet worker");

    processor->selectCabinetBlendMicrophone(Slot::cabinet, CabinetMicrophone::weftR1);
    primary = ready(*processor, Slot::cabinet);
    processor->selectCabinetMicAdjustment(Slot::cabinet, CabinetMic::second, primary.cabinet, CabinetMicrophone::weftR1, blend);
    primary = ready(*processor, Slot::cabinet);
    expect(primary.primaryAdjustment == front && primary.secondaryAdjustment == blend,
           "Editing the secondary microphone changed the first microphone");
    expect(processor->duplicateEffect(Slot::cabinet), "Could not duplicate the modeled cabinet");
    auto duplicate = ready(*processor, Slot::cabinet2);
    processor->selectCabinetMicAdjustment(Slot::cabinet2, CabinetMic::first, duplicate.cabinet, duplicate.microphone, copied);
    duplicate = ready(*processor, Slot::cabinet2);
    expect(duplicate.primaryAdjustment == copied && duplicate.secondaryAdjustment == blend
           && processor->assetStatus(Slot::cabinet).primaryAdjustment == front && processor->getLatencySamples() == latency,
           "The duplicate did not retain independent microphone placement or stable latency");
    verifyAutomation(folder, { duplicate.cabinet, duplicate.microphone, duplicate.blendMicrophone,
                               duplicate.primaryAdjustment, duplicate.secondaryAdjustment });

    juce::MemoryBlock saved;
    processor->getStateInformation(saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    expect(xml != nullptr && xml->getIntAttribute("version") == 114, "The rig omitted the microphone position schema");
    xml->setAttribute("cabinetMicPosition", "0,-900,0");
    juce::MemoryBlock invalid;
    juce::AudioProcessor::copyXmlToBinary(*xml, invalid);
    expect(!processor->importState(invalid.getData(), static_cast<int>(invalid.getSize())), "The rig accepted a negative mic distance");
    for (const auto* attribute : { "cabinetMicPosition", "cabinetBlendMicPosition", "cabinetMicPosition2", "cabinetBlendMicPosition2" })
        xml->removeAttribute(attribute);
    xml->setAttribute("version", 113);
    juce::MemoryBlock legacy;
    juce::AudioProcessor::copyXmlToBinary(*xml, legacy);
    expect(processor->importState(legacy.getData(), static_cast<int>(legacy.getSize()))
           && ready(*processor, Slot::cabinet).primaryAdjustment == CabinetMicAdjustment {}
           && ready(*processor, Slot::cabinet2).secondaryAdjustment == CabinetMicAdjustment {},
           "Earlier rigs did not retain their original microphone geometry");
    expect(processor->importState(saved.getData(), static_cast<int>(saved.getSize()))
           && ready(*processor, Slot::cabinet).primaryAdjustment == front
           && ready(*processor, Slot::cabinet2).primaryAdjustment == copied
           && processor->assetStatus(Slot::cabinet2).secondaryAdjustment == blend,
           "The adjusted microphone coordinates did not survive rig recall");
    processor->releaseResources();
}
