#include "ui/components/gear/GearBrowser.h"

#include <cstdlib>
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

/// Check that dimming preserves opaque surfaces, soft edges, and transparent areas of shared artwork.
void verifyBypassArtwork()
{
    juce::Image source(juce::Image::ARGB, 3, 1, true);
    const juce::Colour casing(0xffc8a080), edge(0x80c8a080);
    source.setPixelAt(0, 0, casing);
    source.setPixelAt(1, 0, edge);
    HardwareArtwork artwork;
    expect(artwork.forDisplay(source, true) == source, "Enabled hardware should use its original artwork");
    const auto bypassed = artwork.forDisplay(source, false);
    expect(bypassed == artwork.forDisplay(source, false), "Bypassed hardware should reuse its darkened artwork");
    expect(bypassed.getPixelAt(0, 0).isOpaque() && bypassed.getPixelAt(0, 0).getRed() < casing.getRed(),
           "The bypassed casing should be darker and opaque");
    expect(bypassed.getPixelAt(1, 0).getAlpha() == edge.getAlpha() && bypassed.getPixelAt(2, 0).isTransparent(),
           "Dimming hardware should preserve its transparent edges");
    expect(source.getPixelAt(0, 0) == casing, "Dimming changed the shared original artwork");
}

/// Verify that actual gear tiles keep the signal line or browser surface behind their bypassed artwork.
void verifyBypassTiles()
{
    for (const auto slot : { Slot::wah, Slot::amp, Slot::cabinet })
    {
        GearTile tile(slot, GearTile::Style::chain);
        tile.setSize(180, 220);
        const auto render = [&](juce::Colour back)
        {
            juce::Image image(juce::Image::RGB, tile.getWidth(), tile.getHeight(), true);
            juce::Graphics graphics(image);
            graphics.fillAll(back);
            tile.paintButton(graphics, false, false);
            return image;
        };
        for (const auto [style, body] : { std::pair { GearTile::Style::chain, juce::Point<int> { 90, 98 } },
                                        std::pair { GearTile::Style::browserList, juce::Point<int> { 47, 110 } },
                                        std::pair { GearTile::Style::browserGrid, juce::Point<int> { 90, 90 } } })
        {
            tile.setStyle(style);
            tile.setActive(true);
            const auto lit = render(juce::Colours::black);
            const auto enabled = lit.getPixelAt(body.x, body.y);
            const auto enabledOnBright = render(juce::Colours::magenta).getPixelAt(body.x, body.y);
            tile.setActive(false);
            const auto dark = render(juce::Colours::black);
            const auto bright = render(juce::Colours::magenta);
            const auto darkBody = dark.getPixelAt(body.x, body.y);
            const auto brightBody = bright.getPixelAt(body.x, body.y);
            // Compare background transmission against the original, allowing rounding in the fitted image.
            const auto redChange = brightBody.getRed() - darkBody.getRed();
            const auto blueChange = brightBody.getBlue() - darkBody.getBlue();
            expect(std::abs(redChange - (enabledOnBright.getRed() - enabled.getRed())) <= 2
                       && std::abs(blueChange - (enabledOnBright.getBlue() - enabled.getBlue())) <= 2,
                   "Bypass increased the amount of background showing through the hardware body");
            // A groove in the black tread can round to the same peak channel after fitting.
            // Check a patch of the casing so an isolated black pixel cannot mask the dimming.
            const auto brightness = [body](const juce::Image& image)
            {
                float total = 0.0f;
                for (int y = body.y - 4; y <= body.y + 4; ++y)
                    for (int x = body.x - 4; x <= body.x + 4; ++x)
                        total += image.getPixelAt(x, y).getBrightness();
                return total;
            };
            expect(brightness(dark) < 0.8f * brightness(lit), "The bypassed tile should remain visibly dimmed");
            expect(dark.getPixelAt(0, 0) != bright.getPixelAt(0, 0), "Bypass should leave the space around the hardware visible");
        }
    }
}
} // namespace

/// Check the icon controls and catalog results through the browser's normal click callbacks.
void runGearBrowserTests()
{
    verifyBypassArtwork();
    verifyBypassTiles();
    GearBrowser browser;
    browser.setSize(360, 700);
    auto& cards = *findChild<juce::Viewport>(browser).getViewedComponent();
    auto& list = findChild<IconButton>(browser, "List");
    auto& tiles = findChild<IconButton>(browser, "Tiles");
    auto& all = findChild<IconButton>(browser, "All");
    auto& amps = findChild<IconButton>(browser, "Amps");
    auto& pedals = findChild<IconButton>(browser, "Pedals");
    auto& cabs = findChild<IconButton>(browser, "Cabs");
    for (auto* button : { &list, &tiles, &all, &amps, &pedals, &cabs })
        expect(button->isToggleable() && button->getTitle().isNotEmpty() && button->getTooltip() == button->getTitle(),
               "Each Gear icon needs a toggle state, accessible title, and matching tooltip");
    expect(list.getToggleState() && all.getToggleState(), "Gear should start in List with All selected");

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
    tiles.onClick();
    expect(tiles.getToggleState() && !list.getToggleState(), "Tiles should replace the List selection");
    expectFullCatalog();

    std::optional<AmpModel> pickedAmp;
    browser.onAmpSelect = [&](AmpModel model) { pickedAmp = model; };
    findChild<GearTile>(cards, juce::String::fromUTF8(ampDevices[index(AmpModel::loxley)].title)).onClick();
    expect(pickedAmp == AmpModel::loxley, "All should let the user select a factory amp");

    amps.onClick();
    expect(visibleGear(cards).size() == static_cast<int>(ampModelNames.size()), "Amps should show only factory amps");
    cabs.onClick();
    expect(visibleGear(cards).size() == static_cast<int>(cabinetModels.size()), "Cabs should show only factory cabinets");
    pedals.onClick();
    expect(pedals.getToggleState() && !amps.getToggleState() && !cabs.getToggleState() && !all.getToggleState(),
           "Only the selected Gear category should be highlighted");
    expect(visibleGear(cards).size() == static_cast<int>(studioDevices.size()) - 2,
           "Pedals should show the complete factory pedal catalog only");
    list.onClick();
    expect(list.getToggleState() && !tiles.getToggleState() && pedals.getToggleState(),
           "Changing the view should preserve the category selection");
    all.onClick();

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
