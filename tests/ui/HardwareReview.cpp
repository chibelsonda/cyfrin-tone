#include "apps/plugin/Processor.h"
#include "ui/components/gear/GearTile.h"
#include "ui/hardware/HardwareStage.h"
#include "ui/hardware/CabinetPanel.h"

#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace cyfrin;
using namespace cyfrin::ui;

/// Capture the actual JUCE component hierarchy on the message thread, without opening a device.
void snapshot(juce::Component& component, const juce::File& file, float scale)
{
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, scale);
    juce::FileOutputStream output(file);
    if (!output.openedOk() || !output.setPosition(0) || !output.truncate().wasOk() ||
        !juce::PNGImageFormat().writeImageToStream(image, output))
        throw std::runtime_error("Cannot write " + file.getFullPathName().toStdString());
}

/// Measure marker travel at five positions across the control's arc. Pixels unique
/// to one frame isolate the marker without a reference image for each finish.
void verifyDialAlignment(juce::Slider& slider)
{
    constexpr int size = 128;
    const auto arc = slider.getRotaryParameters();
    const bool flat = slider.getProperties()["flatDial"];
    const bool blade = slider.getProperties()["panelKnob"].toString() == "dial_top_chicken_png";
    std::array<juce::Image, 5> frames;
    for (int i = 0; i < 5; ++i)
    {
        frames[i] = juce::Image(juce::Image::ARGB, size, size, true);
        juce::Graphics g(frames[i]);
        slider.getLookAndFeel().drawRotarySlider(g, 0, 0, size, size, i * .25f, arc.startAngleRadians,
                                                  arc.endAngleRadians, slider);
        if (flat && frames[i].getPixelAt(size / 2, size / 2) != raised)
            throw std::runtime_error("Unexpected cabinet dial surface on " + slider.getTitle().toStdString());
    }
    const juce::Point<float> centre(size * .5f, size * .5f);
    for (int i = 0; i < 5; ++i)
    {
        juce::Point<float> total;
        int count = 0;
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                // The cream blade casts a directional shadow. Measure its bright tip,
                // excluding the shadow and the counterweight on the opposite side.
                const auto point = juce::Point<float>(x + .5f, y + .5f);
                const auto pixel = frames[i].getPixelAt(x, y);
                // Cabinet UI dials change both the pointer and the surrounding value arc.
                if (flat && centre.getDistanceFrom(point) > size * .32f)
                    continue;
                if (blade && (centre.getDistanceFrom(point) < size * .34f || pixel.getBrightness() < .65f))
                    continue;
                if (pixel != frames[(i + 1) % 5].getPixelAt(x, y) && pixel != frames[(i + 2) % 5].getPixelAt(x, y))
                {
                    total += point;
                    ++count;
                }
            }
        // Inlays sit at different radii. Compare direction against the printed arc at the measured radius.
        const auto marker = total / static_cast<float>(std::max(1, count));
        const auto radius = centre.getDistanceFrom(marker);
        const auto angle = (i - 2) * .4f * juce::MathConstants<float>::pi;
        const auto expected = centre.getPointOnCircumference(radius, angle);
        if (radius < size * .15f || radius > size * .42f || expected.getDistanceFrom(marker) > 2.0f)
            throw std::runtime_error(("Off-axis marker on " + slider.getTitle() + " at step " + String(i)
                                      + ", measured " + marker.toString() + ", expected " + expected.toString()).toStdString());
    }
}

/// Exclude treadles, linear faders and the separate numeric controls.
bool isMountedDial(const juce::Slider& slider)
{
    return slider.isVisible() && slider.getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag
           && static_cast<bool>(slider.getProperties()["mounted"]);
}

/// Compare actual JUCE drawing areas after fitting each pedal to the stage.
/// Rounding individual edges can otherwise produce different diameters across rows.
void verifyPedalSizes(juce::Component& panel, const String& assetId, int expected)
{
    int diameter = 0, checked = 0;
    for (auto* child : panel.getChildren())
    {
        auto* slider = dynamic_cast<juce::Slider*>(child);
        if (slider == nullptr || !isMountedDial(*slider))
            continue;
        const auto bounds = slider->getLookAndFeel().getSliderLayout(*slider).sliderBounds;
        if (checked == 0)
            diameter = bounds.getWidth();
        if (diameter <= 0 || bounds.getWidth() != diameter || bounds.getHeight() != diameter)
            throw std::runtime_error("Unequal knob sizes on " + assetId.toStdString());
        ++checked;
    }
    if (checked != expected)
        throw std::runtime_error("Missing mounted knob on " + assetId.toStdString());
}

/// Exercise mounted controls and all cabinet dials, including mic blend and
/// delay while the optional second microphone is hidden.
void verifyPanelDials(juce::Component& panel, const String& assetId, int expected)
{
    int checked = 0;
    for (auto* child : panel.getChildren())
    {
        auto* slider = dynamic_cast<juce::Slider*>(child);
        if (slider == nullptr)
            continue;
        const bool cabinet = slider->getProperties()["flatDial"];
        if (cabinet || isMountedDial(*slider))
        {
            verifyDialAlignment(*slider);
            ++checked;
        }
    }
    if (checked != expected)
        throw std::runtime_error(("Expected " + String(expected) + " dials on " + assetId + ", found " + String(checked)).toStdString());
    std::cout << assetId << " checked " << checked << " dials at five angles each\n";
}

/// Drive the actual host parameters in both directions and verify that each mounted slider
/// follows its attachment. Restore every value before capturing the next presentation.
/// @return Number of mounted rotary controls expected at every stage size.
int verifySliders(Processor& processor, const StudioDevice& device, juce::Component& panel)
{
    const auto entry = hardwareManifestEntry(device.assetId);
    const auto& controls = *entry["controls"].getArray();
    const auto expected = static_cast<int>(std::count_if(controls.begin(), controls.end(), [](const auto& control) {
        return control["type"].toString() == "rotary";
    }));
    verifyPanelDials(panel, device.assetId, expected);
    for (const auto& control : controls)
    {
        if (control["type"].toString() == "toggle")
            continue;
        const auto id = control["parameter"].toString();
        const auto definition =
            std::find_if(parameters.begin(), parameters.end(), [&](const auto& param) { return id == param.id; });
        if (definition == parameters.end())
            throw std::runtime_error("Unknown control " + id.toStdString());
        auto* bound = processor.automation().getParameter(
            Processor::parameterId(primarySlot(device.effect), static_cast<Param>(definition - parameters.begin())));
        const auto initial = bound->getValue();
        std::vector<std::pair<juce::Slider*, double>> values;
        for (auto* child : panel.getChildren())
            if (auto* slider = dynamic_cast<juce::Slider*>(child); slider && slider->isVisible())
                values.emplace_back(slider, slider->getValue());
        bound->setValueNotifyingHost(initial < .5f ? 1.0f : 0.0f);
        const auto moved = std::count_if(values.begin(), values.end(),
                                         [](const auto& pair) { return pair.first->getValue() != pair.second; });
        bound->setValueNotifyingHost(initial);
        if (moved != 1 ||
            std::any_of(values.begin(), values.end(), [](const auto& pair) { return pair.first->getValue() != pair.second; }))
            throw std::runtime_error("Slider did not follow " + id.toStdString() + " on " + device.assetId);
    }
    return expected;
}

/// Exercise fitted controls at two viewport sizes, then both tile layouts at device and double resolution.
void capture(Processor& processor, const StudioDevice& device, const juce::File& folder, AmpModel model = AmpModel::vesper)
{
    const auto slot = primarySlot(device.effect);
    const auto amp = device.effect == Effect::amp;
    if (amp)
        processor.selectAmpModel(slot, model);
    const auto parameter = [&](Param id) { return processor.automation().getParameter(Processor::parameterId(slot, id)); };
    auto* enabled = parameter(effectSwitches[static_cast<std::size_t>(device.effect)]);
    enabled->setValueNotifyingHost(1.0f);
    HardwareStage stage(processor);
    stage.show(slot);
    stage.refresh();
    GearTile browser(slot, GearTile::Style::browserGrid), chain(slot, GearTile::Style::chain);
    browser.setSize(204, 148);
    chain.setSize(144, 100);
    if (amp)
    {
        browser.setAmpModel(model);
        chain.setAmpModel(model);
    }
    const auto path = [&](const char* suffix) { return folder.getChildFile(String(device.assetId) + suffix + ".png"); };
    stage.setSize(900, 484);
    auto* panel = stage.getChildComponent(stage.getNumChildComponents() - 1);
    const auto rotaryCount = verifySliders(processor, device, *panel);
    snapshot(stage, path("-stage"), 1);
    if (!amp)
    {
        auto* bound = device.effect == Effect::freeze ? parameter(Param::freezeHold) : enabled;
        verifyPedalSizes(*panel, device.assetId, rotaryCount);
        juce::Button* foot = nullptr;
        for (auto* child : panel->getChildren())
            if (child->getTitle() == "Effect footswitch" || child->getTitle() == "Freeze hold")
                foot = dynamic_cast<juce::Button*>(child);
        if (foot == nullptr || !foot->isVisible())
            throw std::runtime_error("Missing switch on " + String(device.assetId).toStdString());
        const auto initial = bound->getValue();
        foot->setToggleState(initial < 0.5f, juce::sendNotificationSync);
        if (bound->getValue() == initial)
            throw std::runtime_error("Unbound switch on " + String(device.assetId).toStdString());
        bound->setValueNotifyingHost(initial);
        enabled->setValueNotifyingHost(0.0f);
        stage.refresh();
        snapshot(stage, path("-bypass"), 1);
        enabled->setValueNotifyingHost(1.0f);
        stage.refresh();
    }
    snapshot(browser, path("-gear"), 1);
    snapshot(chain, path("-chain"), 1);
    stage.setSize(608, 314);
    if (!amp)
        verifyPedalSizes(*panel, device.assetId, rotaryCount);
    snapshot(stage, path("-compact"), 2);
    snapshot(browser, path("-gear2"), 2);
    snapshot(chain, path("-chain2"), 2);
}

/// Exercise each cabinet model through the same selection path as the Gear menu.
void captureCabinet(Processor& processor, const juce::File& folder, CabinetModel model)
{
    const auto slot = primarySlot(Effect::cabinet);
    processor.selectCabinetModel(slot, model);
    if (processor.assetStatus(slot).cabinet != model)
        throw std::runtime_error("Cabinet selection failed");
    CabinetPanel panel(processor);
    panel.show(slot);
    panel.refresh();
    GearTile browser(slot, GearTile::Style::browserGrid), chain(slot, GearTile::Style::chain);
    browser.setCabinetModel(model);
    chain.setCabinetModel(model);
    browser.setSize(204, 148);
    chain.setSize(144, 100);
    const auto path = [&](const char* suffix) {
        return folder.getChildFile(String(cabinetDevices[index(model)].assetId) + suffix + ".png");
    };
    panel.setSize(900, 238);
    verifyPanelDials(panel, cabinetDevices[index(model)].assetId, 7);
    snapshot(panel, path("-stage"), 1);
    snapshot(browser, path("-gear"), 1);
    snapshot(chain, path("-chain"), 1);
    panel.setSize(720, 170);
    snapshot(panel, path("-compact"), 2);
    snapshot(browser, path("-gear2"), 2);
    snapshot(chain, path("-chain2"), 2);
}

/// Measure repeated native rotary paints on a fixed software surface after the first texture lookup.
void timeDial(StudioLook& look)
{
    juce::Slider slider;
    slider.getProperties().set("mounted", true);
    slider.getProperties().set(
        "panelKnob",
        hardwareManifestEntry("gate").getProperty("controls", {})[0]["sprite"].toString().replaceCharacter('.', '_'));
    for (const int width : {54, 108})
    {
        juce::Image output(juce::Image::ARGB, width, width, true);
        juce::Graphics graphics(output);
        const auto paint = [&](int frame) {
            look.drawRotarySlider(graphics, 0, 0, width, width, float(frame % 201) / 200.0f, 4.04f, 8.52f, slider);
        };
        paint(0);
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 2000; ++i)
            paint(i);
        const auto elapsed = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start);
        std::cout << width << " px, " << elapsed.count() / 2000 << " us per dial\n";
    }
}
} // namespace

/// Run manually with an output directory and an optional exact asset ID.
int main(int argc, char** argv)
{
    try
    {
        if (argc < 2 || argc > 3)
            return 2;
        juce::ScopedJuceInitialiser_GUI init;
        StudioLook look;
        juce::LookAndFeel::setDefaultLookAndFeel(&look);
        const auto reset = juce::ScopeGuard{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
        Processor processor;
        const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]);
        if (folder.createDirectory().failed())
            return 2;
        const auto matches = [&](const auto& device) { return argc == 2 || String(argv[2]) == device.assetId; };
        int count = 0;
        for (const auto& device : studioDevices)
            if (isPedalCategory(device.category) && matches(device))
            {
                capture(processor, device, folder);
                ++count;
            }
        for (std::size_t i = 0; i < ampDevices.size(); ++i)
            if (matches(ampDevices[i]))
            {
                capture(processor, ampDevices[i], folder, static_cast<AmpModel>(i));
                ++count;
            }
        for (std::size_t i = 0; i < cabinetDevices.size(); ++i)
            if (matches(cabinetDevices[i]))
            {
                captureCabinet(processor, folder, static_cast<CabinetModel>(i));
                ++count;
            }
        std::cout << count << " devices captured\n";
        timeDial(look);
        return count == 0 ? 1 : 0;
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
