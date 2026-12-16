#include "apps/plugin/Processor.h"
#include "core/serialization/Wave.h"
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

/// Find the Room control by its accessible name in the selected cabinet panel.
juce::Slider& roomControl(ui::CabinetPanel& panel)
{
    for (auto* component : panel.getChildren())
        if (auto* slider = dynamic_cast<juce::Slider*>(component); slider && slider->getTitle() == "Cabinet room ambience")
            return *slider;
    throw std::runtime_error("The cabinet panel did not expose its Room control");
}

/// Load a disposable IR and wait for the control-side asset preparation to publish it.
void selectCustomCabinet(Processor& processor, Slot slot, const juce::File& folder)
{
    using namespace std::chrono_literals;
    const auto file = folder.getChildFile("Room test IR.wav");
    writeWave(file.getFullPathName().toStdString(), { 48000, { 0.6f, 0.2f, -0.1f }, {} });
    processor.requestAsset(slot, file);
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (processor.assetStatus(slot).loading && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(2ms);
    expect(processor.assetStatus(slot).custom, "The cabinet panel test could not load a custom IR");
}
} // namespace

/// Check real editor bindings, both cabinet slots, legacy rigs and effect presets, and imported IR visibility.
void runCabinetRoomRecallTests(const juce::File& folder)
{
    using namespace cyfrin;
    auto processor = std::make_unique<Processor>();
    processor->prepareToPlay(48000.0, 128);
    expect(processor->selectFactoryPreset(0) && processor->duplicateEffect(Slot::cabinet),
           "Could not prepare the two cabinet slots");
    const auto level = [&](Slot slot)
    {
        const auto* value = processor->automation().getRawParameterValue(Processor::parameterId(slot, Param::cabRoom));
        expect(value != nullptr, "A cabinet slot lacks its automatable Room parameter");
        return value->load();
    };
    const auto legacyEffect = processor->exportEffectPreset(Slot::cabinet);
    expect(legacyEffect.find("cab_room=") == std::string::npos && level(Slot::cabinet) == 0.0f && level(Slot::cabinet2) == 0.0f,
           "The factory rig should retain the original dry cabinet blend");

    ui::CabinetPanel panel(*processor);
    panel.setSize(560, 175);
    auto& room = roomControl(panel);
    const auto latency = processor->getLatencySamples();
    const auto select = [&](Slot slot, double value)
    {
        panel.show(slot);
        expect(room.isVisible() && !room.getBounds().isEmpty() && panel.getLocalBounds().contains(room.getBounds()),
               "The Room control is hidden or clipped in the compact editor");
        room.setValue(value, juce::sendNotificationSync);
    };
    select(Slot::cabinet, 25.0);
    select(Slot::cabinet2, 67.0);
    expect(level(Slot::cabinet) == 25.0f && level(Slot::cabinet2) == 67.0f,
           "The two cabinet panels changed the same Room setting");
    expect(processor->getLatencySamples() == latency, "The Room setting changed the plug-in latency");

    juce::MemoryBlock saved;
    processor->getStateInformation(saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    expect(xml != nullptr && xml->getIntAttribute("version") == 113, "The room rig did not use version 113");
    for (const auto slot : { Slot::cabinet, Slot::cabinet2 })
    {
        auto* entry = xml->getChildByAttribute("id", Processor::parameterId(slot, Param::cabRoom));
        expect(entry != nullptr, "The saved room rig omitted a cabinet slot");
        xml->removeChildElement(entry, true);
    }
    xml->setAttribute("version", 112);
    juce::MemoryBlock legacy;
    juce::AudioProcessor::copyXmlToBinary(*xml, legacy);
    expect(processor->importEffectPreset(Slot::cabinet2, processor->exportEffectPreset(Slot::cabinet))
           && level(Slot::cabinet2) == 25.0f, "The effect preset lost the Room value");
    expect(processor->importEffectPreset(Slot::cabinet2, legacyEffect) && level(Slot::cabinet2) == 0.0f,
           "An older cabinet effect preset did not restore zero room");
    expect(processor->importState(legacy.getData(), static_cast<int>(legacy.getSize()))
           && level(Slot::cabinet) == 0.0f && level(Slot::cabinet2) == 0.0f, "An older rig enabled the room return");
    expect(processor->importState(saved.getData(), static_cast<int>(saved.getSize()))
           && level(Slot::cabinet) == 25.0f && level(Slot::cabinet2) == 67.0f, "Rig recall lost one of the Room settings");

    selectCustomCabinet(*processor, Slot::cabinet2, folder);
    panel.refresh();
    expect(!room.isVisible(), "The cabinet editor showed a modeled Room control for a custom IR");
    select(Slot::cabinet, 32.0);
    expect(level(Slot::cabinet2) == 67.0f, "Switching to a custom IR cleared the saved room value");
    selectCustomCabinet(*processor, Slot::cabinet, folder);
    ui::CabinetPanel reopened(*processor);
    reopened.setSize(560, 175);
    expect(!roomControl(reopened).isVisible(), "A newly opened custom cabinet showed a modeled Room control");
    processor->releaseResources();
}
