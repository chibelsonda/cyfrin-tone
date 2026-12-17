#include "apps/plugin/Processor.h"
#include "ui/hardware/HardwareStage.h"
#include "ui/hardware/StudioDevices.h"

#include <stdexcept>
#include <string>

namespace cyfrin::test
{
namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

/// Locate the chooser in the currently visible hardware view.
juce::ComboBox* oversamplingChooser(juce::Component& component, juce::StringRef title)
{
    for (auto* child : component.getChildren())
    {
        if (!child->isVisible())
            continue;
        if (auto* choice = dynamic_cast<juce::ComboBox*>(child); choice && choice->getTitle() == title)
            return choice;
        if (auto* choice = oversamplingChooser(*child, title))
            return choice;
    }
    return nullptr;
}
/// Exercise the nonlinear device's editor, slot state, effect presets, and legacy rig schema.
void verifyRecall(Processor& processor, Slot primary, Slot duplicate, Param control, juce::StringRef title, int version)
{
    expect(processor.selectFactoryPreset(0), "Could not load the reference rig");
    expect(processor.routingState().chain.contains(primary) || processor.insertEffect(primary), "Could not add the tested pedal");
    expect(processor.duplicateEffect(primary), "Could not prepare two device slots");
    const auto current = [&](Slot slot)
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, control));
        expect(parameter != nullptr, "A slot is missing its oversampling parameter");
        return parameter->convertFrom0to1(parameter->getValue());
    };
    const auto& info = parameters[index(control)];
    const auto key = std::string(info.id) + "=";
    const auto stock = info.initial;
    const auto lastChoice = static_cast<int>(info.maximum) + 1;
    const auto legacyEffect = processor.exportEffectPreset(primary);
    expect(legacyEffect.find(key) == std::string::npos && current(primary) == stock && current(duplicate) == stock,
           "Default effect presets must retain the stock ratio");

    ui::HardwareStage stage(processor);
    stage.setSize(320, 350);
    const auto latency = processor.getLatencySamples();
    const auto select = [&](Slot slot, int choiceId)
    {
        stage.show(slot);
        auto* chooser = oversamplingChooser(stage, title);
        expect(chooser && chooser->getNumItems() == lastChoice && !chooser->getBounds().isEmpty()
               && chooser->getParentComponent()->getLocalBounds().contains(chooser->getBounds()),
               "The oversampling selector is missing or clipped in the compact editor");
        chooser->setSelectedId(choiceId, juce::sendNotificationSync);
    };
    select(primary, lastChoice);
    select(duplicate, 1);
    expect(current(primary) == info.maximum && current(duplicate) == 0.0f, "The two hardware selectors changed the same slot");
    expect(processor.getLatencySamples() == latency, "Oversampling changed the host's latency");

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    expect(xml && xml->getIntAttribute("version") == version, "A rig with nondefault oversampling did not use its own version");
    const auto removeFromPreviousSchema = [&xml](Effect effect, Param param)
    {
        for (const auto slot : { primarySlot(effect), duplicateSlot(effect) })
        {
            auto* entry = xml->getChildByAttribute("id", Processor::parameterId(slot, param));
            expect(entry != nullptr, "A saved slot is missing its oversampling setting");
            xml->removeChildElement(entry, true);
        }
    };
    // The previous schema lacks every parameter introduced in the same version.
    if (lastChoice == 2)
        for (const auto& [effect, param] : selectableDriveOversampling)
            removeFromPreviousSchema(effect, param);
    else
        removeFromPreviousSchema(effectOf(primary), control);
    xml->setAttribute("version", version - 1);
    juce::MemoryBlock legacyRig;
    juce::AudioProcessor::copyXmlToBinary(*xml, legacyRig);

    const auto edited = stock == info.maximum ? duplicate : primary;
    const auto target = edited == primary ? duplicate : primary;
    const auto changed = current(edited);
    auto editedEffect = processor.exportEffectPreset(edited);
    expect(processor.importEffectPreset(target, editedEffect) && current(target) == changed,
           "Effect preset transfer lost oversampling quality");
    const auto setting = editedEffect.find(key + std::to_string(static_cast<int>(changed)));
    expect(setting != std::string::npos, "The nondefault ratio was omitted from its effect preset");
    editedEffect.replace(setting + key.size(), 1, "0.5");
    expect(!processor.importEffectPreset(target, editedEffect), "The effect accepted a fractional oversampling choice");
    expect(processor.importEffectPreset(target, legacyEffect) && current(target) == stock,
           "An old effect preset did not restore the stock ratio");

    expect(processor.importState(legacyRig.getData(), static_cast<int>(legacyRig.getSize()))
           && current(primary) == stock && current(duplicate) == stock, "Legacy rig recall changed the default quality");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize()))
           && current(primary) == info.maximum && current(duplicate) == 0.0f, "Rig recall lost independent oversampling choices");
}
/// Count the mounted knobs and locate the optional lever in the active compact panel.
void inspectPanel(juce::Component& parent, juce::StringRef label, int& knobs, juce::Button*& lever)
{
    for (auto* child : parent.getChildren())
    {
        if (!child->isVisible())
            continue;
        if (dynamic_cast<juce::Slider*>(child) && !child->getBounds().isEmpty())
            ++knobs;
        if (child->getTitle() == label && !child->getBounds().isEmpty())
            if (auto* button = dynamic_cast<juce::Button*>(child))
                lever = button;
        inspectPanel(*child, label, knobs, lever);
    }
}

/// Check mounted Redvale controls and the independent, backwards-compatible chorus range.
void redvalePanels(Processor& processor)
{
    expect(processor.selectFactoryPreset(0), "Could not reset the rack for Redvale");
    ui::HardwareStage stage(processor);
    stage.setSize(320, 350);
    for (auto slot : { Slot::redvaleDriveOne, Slot::redvaleDriveTwo, Slot::redvaleChorus })
    {
        expect(processor.insertEffect(slot), "Could not mount Redvale pedal");
        stage.show(slot);
        stage.refresh();
        auto knobs = 0;
        juce::Button* lever = nullptr;
        const bool chorus = slot == Slot::redvaleChorus;
        inspectPanel(stage, chorus ? "Wide" : "Hi Peak", knobs, lever);
        expect(knobs == (chorus ? 4 : 3), "A Redvale panel lost its mounted knobs");
        if (slot != Slot::redvaleDriveOne)
            expect(lever != nullptr, "A Redvale panel lost its lever");
        if (!chorus)
            continue;

        expect(processor.duplicateEffect(slot), "Could not duplicate the chorus");
        const auto wide = [&](Slot target)
        {
            return processor.automation().getParameter(Processor::parameterId(target, Param::redvaleChorusWide))->getValue();
        };
        constexpr auto copy = Slot::redvaleChorus2;
        const auto legacy = processor.exportEffectPreset(slot);
        juce::MemoryBlock original, saved;
        processor.getStateInformation(original);
        lever->setToggleState(true, juce::sendNotificationSync);
        expect(wide(slot) == 1 && wide(copy) == 0, "Chorus range was linked across slots");
        processor.getStateInformation(saved);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
        expect(xml && xml->getIntAttribute("version") == 120, "Wide chorus did not write schema 120");
        expect(processor.importEffectPreset(copy, processor.exportEffectPreset(slot)) && wide(copy) == 1
               && processor.importEffectPreset(copy, legacy) && wide(copy) == 0, "Chorus effect recall lost its range");
        expect(processor.importState(original.getData(), static_cast<int>(original.getSize())) && wide(slot) == 0
               && processor.importState(saved.getData(), static_cast<int>(saved.getSize())) && wide(slot) == 1 && wide(copy) == 0,
               "Chorus rig recall lost its range");
    }
}
} // namespace

/// Verify independent quality on both slots of all selectable devices through the shared editor.
void oversamplingRecall(Processor& processor)
{
    redvalePanels(processor);
    verifyRecall(processor, Slot::drive, Slot::drive2, Param::driveOversampling, "Ember oversampling", 110);
    verifyRecall(processor, Slot::amp, Slot::amp2, Param::ampOversampling, "Circuit amp oversampling", 111);
    for (const auto& [effect, control] : selectableDriveOversampling)
    {
        const auto primary = primarySlot(effect);
        const auto title = ui::slotTitle(primary) + " oversampling";
        verifyRecall(processor, primary, duplicateSlot(effect), control, title, 112);
    }
}

/// Verify a loaded neural capture does not expose the circuit quality control.
void verifyCaptureOversamplingHidden(Processor& processor)
{
    ui::HardwareStage stage(processor);
    stage.setSize(320, 350);
    stage.show(Slot::amp);
    stage.refresh();
    expect(oversamplingChooser(stage, "Circuit amp oversampling") == nullptr,
           "A neural capture exposed the circuit oversampling control");
}
} // namespace cyfrin::test
