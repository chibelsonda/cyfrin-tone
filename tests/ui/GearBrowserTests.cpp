#include "ui/components/gear/GearBrowser.h"

#include <optional>
#include <stdexcept>

namespace
{
using namespace cyfrin;
using namespace cyfrin::ui;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

template <typename Type>
Type& findChild(juce::Component& parent, const juce::String& name = {})
{
    for (auto* child : parent.getChildren())
        if (auto* component = dynamic_cast<Type*>(child); component && (name.isEmpty() || component->getName() == name))
            return *component;
    throw std::runtime_error("Missing Gear browser component " + name.toStdString());
}

juce::StringArray visibleGear(const juce::Component& cards)
{
    juce::StringArray names;
    for (const auto* child : cards.getChildren())
        if (const auto* tile = dynamic_cast<const GearTile*>(child); tile && tile->isVisible())
            names.add(tile->getName());
    return names;
}
} // namespace

void runGearBrowserTests()
{
    GearBrowser browser;
    browser.setSize(360, 700);
    auto& cards = *findChild<juce::Viewport>(browser).getViewedComponent();

    const auto expectFullCatalog = [&]
    {
        const auto names = visibleGear(cards);
        expect(names.size() == static_cast<int>(ampModelNames.size() + cabinetModels.size() + studioDevices.size() - 2),
               "All should show the entire factory catalog once");
        for (const auto& amp : ampDevices)
            expect(names.contains(juce::String::fromUTF8(amp.title)), "Missing factory amp in All");
        for (const auto& cabinet : cabinetDevices)
            expect(names.contains(juce::String::fromUTF8(cabinet.title)), "Missing factory cabinet in All");
        for (const auto& device : studioDevices)
            if (isPedalCategory(device.category))
                expect(names.contains(juce::String::fromUTF8(device.title)), "Missing factory pedal in All");
    };

    expectFullCatalog();
    findChild<juce::TextButton>(browser, "Tiles").onClick();
    expectFullCatalog();

    std::optional<AmpModel> pickedAmp;
    browser.onAmpSelect = [&](AmpModel model) { pickedAmp = model; };
    findChild<GearTile>(cards, juce::String::fromUTF8(ampDevices[index(AmpModel::loxley)].title)).onClick();
    expect(pickedAmp == AmpModel::loxley, "All should let the user select a factory amp");

    findChild<juce::TextButton>(browser, "Amps").onClick();
    expect(visibleGear(cards).size() == static_cast<int>(ampModelNames.size()), "Amps should show only factory amps");
    findChild<juce::TextButton>(browser, "Cabs").onClick();
    expect(visibleGear(cards).size() == static_cast<int>(cabinetModels.size()), "Cabs should show only factory cabinets");
    findChild<juce::TextButton>(browser, "All").onClick();

    auto& search = findChild<juce::TextEditor>(browser);
    search.setText("bass", false);
    search.onTextChange();
    const auto matches = visibleGear(cards);
    expect(matches.contains(juce::String::fromUTF8(ampDevices[index(AmpModel::trestle)].title))
               && matches.contains(juce::String::fromUTF8(cabinetDevices[index(CabinetModel::bedrock)].title)),
           "Search in All should include matching factory amps and cabinets");
    search.setText({}, false);
    search.onTextChange();
    expectFullCatalog();

    browser.setAmpModel(Slot::amp, AmpModel::vesper, true);
    browser.setCabinetModel(Slot::cabinet, CabinetModel::foundry, true);
    const auto imported = visibleGear(cards);
    expect(imported.contains("NAM Capture") && imported.contains("Custom IR"), "All should retain imported gear");
    browser.setIncluded(studioEffects | slotBit(Slot::amp2));
    expect(visibleGear(cards).contains("Vesper 50 2"), "All should retain direct access to the second amp slot");
    browser.setIncluded(studioEffects);
    browser.setAmpModel(Slot::amp, AmpModel::vesper);
    browser.setCabinetModel(Slot::cabinet, CabinetModel::foundry, false);
    expectFullCatalog();
}
